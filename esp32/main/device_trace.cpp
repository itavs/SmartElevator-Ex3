#include "device_trace.hpp"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <type_traits>
#include <unistd.h>

namespace smartelevator::esp32_platform {
namespace {
// The queue stores values, never pointers into the configuration or the core.
// Copies preserve embedded NUL in an identifier. Oversize text drops the
// entire record and consumes a sequence number, rather than changing its ID.
struct Text {
    char bytes[128];
    unsigned size;
    void set(std::string_view s) noexcept {
        size = s.size() > sizeof bytes ? sizeof bytes + 1 : s.size();
        if (size && size <= sizeof bytes) std::memcpy(bytes, s.data(), size);
    }
    bool valid() const { return size <= sizeof bytes; }
    std::string_view view() const { return {bytes, size}; }
};

enum class Kind { hello, begin, observation, queue_stop, leg, candidate, decision, rejected, end, close };
constexpr const char* names[] = {"hello","begin","observation","queue_stop","leg","candidate","decision","rejected","end","close"};
struct Record {
    Kind kind;
    std::uint64_t sequence;
    Text request, elevator, detail;
    Floor from, to, floor;
    std::uint64_t persons, count;
    double time, travel, open, service, close, subtotal;
    bool has_persons, has_load, eligible, full, risk, leading, retained, has_request;
    std::int64_t elapsed;
    unsigned heap, min_heap, stack;
};
static_assert(std::is_trivially_copyable<Record>::value);

// One JSON object per datagram. A cap below the common 1500-byte MTU avoids
// large diagnostics and the encoder has no allocating string/JSON operations.
class Datagram {
public:
    void reset() { used_=0; valid_=true; put("{"); }
    void text(const char* key, std::string_view value){ field(key);quote(value); }
    void boolean(const char* key, bool b){ field(key);put(b?"true":"false"); }
    void nil(const char* key){ field(key);put("null"); }
    void number(const char* key, double d){ field(key);format("%.17g",d); }
    void integer(const char* key, std::int64_t n){ field(key);format("%lld",static_cast<long long>(n)); }
    void natural(const char* key, std::uint64_t n){ field(key);format("%llu",static_cast<unsigned long long>(n)); }
    std::string_view finish(){put("}");return valid_?std::string_view(bytes_,used_):std::string_view{};}
private:
    char bytes_[1400];
    std::size_t used_=0;
    bool valid_=true;
    void put(std::string_view s){
        if(!valid_ || s.size()>sizeof(bytes_)-used_){valid_=false;return;}
        std::memcpy(bytes_+used_,s.data(),s.size());used_+=s.size();
    }
    template<class T> void format(const char* pattern,T value){
        char buf[48];int n=std::snprintf(buf,sizeof buf,pattern,value);
        if(n<=0 || static_cast<std::size_t>(n)>=sizeof buf){valid_=false;return;}
        put({buf,static_cast<std::size_t>(n)});
    }
    void field(const char* key){if(used_>1)put(",");quote(key);put(":");}
    void quote(std::string_view s){
        static constexpr char hex[]="0123456789abcdef";
        put("\"");
        for(char c:s){
            unsigned char b=static_cast<unsigned char>(c);
            if(b<32){char esc[]={'\\','u','0','0',hex[b>>4],hex[b&15]};put({esc,sizeof esc});}
            else {if(c=='"' || c=='\\')put("\\");put({&c,1});}
        }
        put("\"");
    }
};

class DeviceTrace final : public transport::SessionTrace {
public:
    void configure(const std::string& address,std::uint16_t port){
        target_.sin_family=AF_INET;target_.sin_port=htons(port);
        target_.sin_addr.s_addr=inet_addr(address.c_str());
    }
    bool start(std::string_view id) noexcept override {
        if(used_ || CONFIG_ESP_MAIN_TASK_STACK_SIZE<12288) return false;
        used_=true;
        session_.set(id);
        socket_=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(socket_<0)return false;
        if(fcntl(socket_,F_SETFL,O_NONBLOCK)<0){::close(socket_);return false;}
        queue_=xQueueCreate(48,sizeof(Record));
        stopped_=xSemaphoreCreateBinary();
        if(!queue_ || !stopped_ ||
           xTaskCreate(sender,"etd_trace",6144,this,tskIDLE_PRIORITY+1,nullptr)!=pdPASS){
            if(queue_)vQueueDelete(queue_);
            if(stopped_)vSemaphoreDelete(stopped_);
            ::close(socket_);
            return false;
        }
        prepare(Kind::hello);submit();
        return true;
    }
    void begin(const OnlineRequest* r) noexcept override {
        request_.set(r?std::string_view(r->request_id):std::string_view{});
        prepare(Kind::begin);
        if(r){out_.has_request=true;out_.from=r->src;out_.to=r->dst;out_.time=r->time_s;}
        submit();
    }
    std::int64_t micros() noexcept override { return esp_timer_get_time(); }
    void observation(const ElevatorState& s,const OnlineRequest* shadow) noexcept override {
        prepare(Kind::observation,s.elevator_id);out_.time=s.time_s;out_.floor=s.floor;out_.count=s.queue.size();
        if(s.persons){out_.has_persons=true;out_.persons=*s.persons;}
        if(s.load_kg){out_.has_load=true;out_.subtotal=*s.load_kg;}
        if(shadow){out_.detail.set(shadow->request_id);out_.from=shadow->src;out_.to=shadow->dst;}
        submit();
        for(std::size_t i=0;i<s.queue.size();++i){
            prepare(Kind::queue_stop,s.elevator_id);out_.count=i;out_.floor=s.queue[i];submit();
        }
    }
    void leg(const std::string& car,const char* phase,Floor from,Floor to,double travel,double open,
             double service,double close,double subtotal) noexcept override {
        prepare(Kind::leg,car);out_.detail.set(phase);out_.from=from;out_.to=to;
        out_.travel=travel;out_.open=open;out_.service=service;out_.close=close;out_.subtotal=subtotal;submit();
    }
    void excluded(const std::string& car,const char* why) noexcept override {
        prepare(Kind::candidate,car);out_.detail.set(why);submit();
    }
    void candidate(const std::string& car,bool full,bool risk,double score,bool leads,const char* why) noexcept override {
        prepare(Kind::candidate,car);out_.eligible=true;out_.full=full;out_.risk=risk;
        out_.subtotal=score;out_.leading=leads;out_.detail.set(why);submit();
    }
    void decision(const Response& r,bool retained,const char* why) noexcept override {
        prepare(Kind::decision,r.elevator_id);out_.retained=retained;out_.detail.set(why);submit();
    }
    void rejected(const Error& e) noexcept override {
        prepare(Kind::rejected);out_.detail.set(e.message);submit();
    }
    void end(std::optional<std::int64_t> elapsed) noexcept override {
        prepare(Kind::end);out_.elapsed=elapsed.value_or(-1);
        out_.heap=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        out_.min_heap=heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        out_.stack=uxTaskGetStackHighWaterMark(nullptr);
        submit();request_.set({});
    }
    void finish(bool normal) noexcept override {
        normal_=normal;
        finished_.store(true,std::memory_order_release);
        // After the final TCP exchange, give the best-effort sender a bounded
        // chance to drain before station teardown. No request waits for UDP.
        // Storage persists for this boot even if the local drain deadline expires.
        if(xSemaphoreTake(stopped_,pdMS_TO_TICKS(750))==pdTRUE) {
            vSemaphoreDelete(stopped_);
            vQueueDelete(queue_);
        }
    }
private:
    bool used_=false, normal_=false;
    Text session_{},request_{};
    Record out_{},in_{};
    Datagram json_;
    sockaddr_in target_{};
    int socket_=-1;
    QueueHandle_t queue_=nullptr;
    SemaphoreHandle_t stopped_=nullptr;
    std::uint64_t sequence_=0,queue_loss_=0,send_loss_=0;
    std::atomic<bool> finished_{false};

    void prepare(Kind kind,std::string_view car={}) noexcept {
        std::memset(&out_,0,sizeof out_);out_.kind=kind;out_.request=request_;out_.elevator.set(car);
        out_.sequence=++sequence_;
    }
    void submit() noexcept {
        if(!out_.request.valid() || !out_.elevator.valid() || !out_.detail.valid() ||
           xQueueSend(queue_,&out_,0)!=pdTRUE)++queue_loss_;
    }
    static void sender(void* arg){
        auto& self=*static_cast<DeviceTrace*>(arg);
        self.drain();
        xSemaphoreGive(self.stopped_);
        vTaskDelete(nullptr);
    }
    void drain(){
        for(;;){
            if(xQueueReceive(queue_,&in_,pdMS_TO_TICKS(10))==pdTRUE)sendRecord(in_);
            else if(finished_.load(std::memory_order_acquire) && uxQueueMessagesWaiting(queue_)==0)break;
        }
        std::memset(&in_,0,sizeof in_);in_.kind=Kind::close;in_.sequence=sequence_+1;
        sendRecord(in_);
        // sendto hands the footer to lwIP. Keep the station alive briefly
        // before teardown so its Wi-Fi transmit queue can actually send it.
        vTaskDelay(pdMS_TO_TICKS(100));
        ::close(socket_);
    }
    void sendRecord(const Record& r){
        auto& j=json_; j.reset();j.natural("v",1);j.text("session",session_.view());
        j.natural("seq",r.sequence);j.text("kind",names[static_cast<unsigned>(r.kind)]);
        j.text("request_id",r.request.view());
        if(r.elevator.size)j.text("elevator_id",r.elevator.view());
        switch(r.kind){
        case Kind::hello:{
            auto* app=esp_app_get_description();j.text("chip",CONFIG_IDF_TARGET);j.text("idf",app->idf_ver);
            j.text("firmware",app->version);
            constexpr char hex[]="0123456789abcdef";
            char elf[64];
            for(unsigned i=0;i<32;++i){
                elf[2*i]=hex[app->app_elf_sha256[i]>>4];
                elf[2*i+1]=hex[app->app_elf_sha256[i]&15];
            }
            j.text("elf_sha256",{elf,sizeof elf});break;
        }
        case Kind::begin:
            if(r.has_request){j.integer("src",r.from);j.integer("dst",r.to);j.number("time_s",r.time);}
            break;
        case Kind::observation:
            j.integer("floor",r.floor);j.number("time_s",r.time);j.natural("queue_size",r.count);
            if(r.has_persons)j.natural("persons",r.persons);else j.nil("persons");
            if(r.has_load)j.number("load_kg",r.subtotal);else j.nil("load_kg");
            if(r.detail.size){j.text("shadow_request_id",r.detail.view());j.integer("shadow_src",r.from);j.integer("shadow_dst",r.to);}
            else j.nil("shadow_request_id");
            break;
        case Kind::queue_stop:j.natural("index",r.count);j.integer("floor",r.floor);break;
        case Kind::leg:
            j.text("phase",r.detail.view());j.integer("from",r.from);j.integer("to",r.to);
            j.number("travel_s",r.travel);j.number("door_open_s",r.open);j.number("service_s",r.service);
            j.number("door_close_s",r.close);j.number("subtotal_s",r.subtotal);break;
        case Kind::candidate:
            j.boolean("eligible",r.eligible);j.text("reason",r.detail.view());
            if(r.eligible){j.boolean("full",r.full);j.boolean("risk",r.risk);
                j.number("score_s",r.subtotal);j.boolean("leading",r.leading);}
            break;
        case Kind::decision:j.text("reason",r.detail.view());j.boolean("retained",r.retained);break;
        case Kind::rejected:j.text("reason",r.detail.view());break;
        case Kind::end:
            if(r.elapsed>=0)j.integer("duration_us",r.elapsed);else j.nil("duration_us");
            j.natural("stack_free_min_bytes",r.stack);j.natural("heap_free_bytes",r.heap);
            j.natural("heap_min_bytes",r.min_heap);break;
        case Kind::close:
            j.boolean("normal",normal_);j.natural("dropped",queue_loss_+send_loss_);
            j.natural("sender_stack_free_min_bytes",uxTaskGetStackHighWaterMark(nullptr));break;
        }
        const auto bytes=j.finish();
        if(bytes.empty() || sendto(socket_,bytes.data(),bytes.size(),0,
                reinterpret_cast<const sockaddr*>(&target_),sizeof target_)!=static_cast<ssize_t>(bytes.size()))++send_loss_;
    }
};
}
transport::SessionTrace* deviceTrace(const std::string& address,std::uint16_t port) {
    static DeviceTrace trace;
    trace.configure(address,port);return &trace;
}
}
