#include "simulation_worker.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/request_csv.hpp"
#include <QThread>
#include <cmath>
#include <QFile>
#include <QJsonDocument>
#include "smartelevator/remote_allocation.hpp"
#include "smartelevator/transport.hpp"

namespace smartelevator {
Result<GuiImport> prepareGuiImport(const QString& configPath,const QString& requestPath,int selection) {
    try {
        const bool remote=isRemoteSelection(selection);
        const qint64 limit=remote ? transport::max_frame : 1024*1024;
        QFile source(configPath);
        if(!source.open(QIODevice::ReadOnly))
            return Error{ErrorCode::io,"Cannot open simulation configuration"};
        const QByteArray bytes=source.read(limit+1);
        if(source.error()!=QFileDevice::NoError)
            return Error{ErrorCode::io,"Cannot read simulation configuration"};
        if(bytes.size()>limit)
            return Error{ErrorCode::resource_limit,remote ? "Remote configuration exceeds 8192 bytes" : "Configuration exceeds 1 MiB"};
        auto raw=bytes.toStdString();
        auto config=remote ? transport::decodeConfiguration(raw) : decodeConfig(raw);
        if(auto* error=std::get_if<Error>(&config))return *error;
        auto& model=std::get<SimulationConfig>(config);
        if(model.building.elevators.size()>(remote ? transport::core_limits.elevators : 64))
            return Error{ErrorCode::resource_limit,remote ? "Remote profile admits at most four elevators" : "GUI admits at most 64 elevators"};
#ifdef _WIN32
        const std::filesystem::path file(requestPath.toStdWString());
#else
        const auto file=std::filesystem::u8path(requestPath.toUtf8().toStdString());
#endif
        auto requests=remote ? loadRequestCsv(file,model,transport::core_limits.history_entries,transport::max_id)
                             : loadRequestCsv(file,model,5000);
        if(auto* error=std::get_if<Error>(&requests))return *error;
        return GuiImport{std::make_shared<GuiImportedDemand>(GuiImportedDemand{
            std::move(raw),std::move(model),std::get<std::vector<Request>>(std::move(requests))})};
    } catch(const std::bad_alloc&) {
        return Error{ErrorCode::resource_limit,"Could not allocate memory to prepare the imported run"};
    } catch(const std::filesystem::filesystem_error&) {
        return Error{ErrorCode::io,"Cannot access the selected requests file"};
    }
}
void SimulationWorker::fail(const std::string& message){if(timer_)timer_->stop();emit fault(generation_,QString::fromStdString(message));}
void SimulationWorker::start(std::uint64_t generation,QString path,std::uint64_t count,QString horizon,double weight,int selection,std::uint16_t remote_port,QString private_ipv4,std::shared_ptr<GuiTraceEvidence> trace,GuiImport imported){
    reset(generation);
    // Native Windows threads may start with different x87 precision. Match the caller's
    // environment so exact original-clock evaluation agrees with the headless CRT thread.
    if(!numeric_environment_valid_||std::fesetenv(&numeric_environment_)!=0){fail("Cannot establish the caller's floating-point environment.");return;}
    try {
        if(count>5000||selection<0||selection>remoteLanSelection){fail("GUI supports at most 5000 originals; select a valid allocation policy.");return;}
        if(isRemoteSelection(selection) && count>transport::core_limits.history_entries){fail("Remote profile admits at most 64 original passengers.");return;}
        auto settings=validateRunSettings(RunSettings{weight});
        if(auto* e=std::get_if<Error>(&settings)){fail(e->message);return;}
        std::string raw;
        Result<SimulationConfig> config=Error{ErrorCode::invalid_input,"Missing configuration"};
        if(imported){config=imported->config;raw=imported->config_json;}
        else if(isRemoteSelection(selection)){QFile file(path);if(!file.open(QIODevice::ReadOnly)||file.size()>8192){fail("Remote configuration must be readable and at most 8192 bytes.");return;}raw=file.readAll().toStdString();config=decodeConfig(raw);}
        else config=loadConfig(path.toStdString());
        if(auto* e=std::get_if<Error>(&config)){fail(e->message);return;}
        const auto& c=std::get<SimulationConfig>(config);
        if(isRemoteSelection(selection) && c.building.elevators.size()>transport::core_limits.elevators){fail("Remote profile admits at most four elevators.");return;}
        RemoteTraceOptions trace_options;
        if(selection==remoteLanSelection && trace){
            const auto configJson=QJsonDocument::fromJson(QByteArray::fromStdString(raw)).object();
            auto building=configJson.value("building").toObject();
            building.remove("address");
            building.remove("name");
            building.remove("metadata");
            {
                std::lock_guard<std::mutex> lock(trace->mutex);
                trace->configuration={{"seed",QString::fromStdString(c.seed)},{"building",building}};
            }
            trace_options.session=trace->session.toStdString();
            trace_options.on_round_trip=[trace](const Response& r,double ms){
                std::lock_guard<std::mutex> lock(trace->mutex);
                // One correlated exchange per attempt in the GUI. The peer admits 64 attempts.
                if(trace->round_trips.size()<64)
                    trace->round_trips.append(QJsonObject{{"request_id",QString::fromStdString(r.request_id)},
                        {"elevator_id",QString::fromStdString(r.elevator_id)},{"round_trip_ms",ms}});
            };
        }
        if(c.building.elevators.size()>64){fail("GUI supports up to 64 elevators. Headless support is documented separately.");return;}
        std::vector<Request> generated;
        if(!imported){
            auto horizon_ms=parseHorizonMilliseconds(horizon.toStdString());
            if(auto* e=std::get_if<Error>(&horizon_ms)){fail(e->message);return;}
            auto requests=generateRequests(c,{count,std::get<std::uint64_t>(horizon_ms)});
            if(auto* e=std::get_if<Error>(&requests)){fail(e->message);return;}
            generated=std::get<std::vector<Request>>(std::move(requests));
        }
        const auto& originals=imported ? imported->originals : generated;
        std::array<std::unique_ptr<RunSession>,2> prepared;
        if(isRemoteSelection(selection)){
            auto endpoint = selection == remoteLanSelection
                ? makeRemoteEndpoint(remote_port, private_ipv4.toStdString(), std::move(trace_options))
                : makeRemoteEndpoint(remote_port);
            if(auto* e=std::get_if<Error>(&endpoint)){fail(e->message);return;}
            auto session=RunSession::prepareRemote(std::move(raw),originals,RunSettings{weight},std::get<std::unique_ptr<AllocationEndpoint>>(std::move(endpoint)));
            if(auto* e=std::get_if<Error>(&session)){fail(e->message);return;}
            prepared[0]=std::get<std::unique_ptr<RunSession>>(std::move(session));prepared[0]->resume();
        }
        for(std::size_t i=0;i<2;++i)if(selection==2||selection==static_cast<int>(i)){
            auto session=RunSession::prepare(c,originals,RunSettings{weight},i==0?AllocationPolicy::estimated_destination:AllocationPolicy::nearest_source);
            if(auto* e=std::get_if<Error>(&session)){fail(e->message);return;}
            prepared[i]=std::move(std::get<std::unique_ptr<RunSession>>(session));prepared[i]->resume();
        }
        sessions_=std::move(prepared);
        if(!timer_){timer_=new QTimer(this);timer_->setInterval(16);connect(timer_,&QTimer::timeout,this,&SimulationWorker::tick);}
        anchor();for(std::size_t i=0;i<2;++i)if(sessions_[i])publish(i);timer_->start();
    }catch(const std::exception& e){fail(e.what());}
}
void SimulationWorker::anchor(){for(std::size_t i=0;i<2;++i)anchor_[i]=sessions_[i]?std::max(cursor_[i],sessions_[i]->now()):0;elapsed_.restart();}
void SimulationWorker::publish(std::size_t i){
    if(terminal_snapshots_[i]){mailbox_->publish({generation_,++serial_[i],i,cursor_[i],terminal_snapshots_[i],terminal_results_[i]});return;}
    auto value=sessions_[i]->snapshot();if(auto* e=std::get_if<Error>(&value)){fail(e->message);return;}
    auto snapshot=std::make_shared<const GuiSnapshot>(std::get<GuiSnapshot>(std::move(value)));
    if(sessions_[i]->terminal()){
        auto result=sessions_[i]->takeResult();if(auto* e=std::get_if<Error>(&result)){fail(e->message);return;}
        terminal_results_[i]=std::make_shared<const RunResult>(std::get<RunResult>(std::move(result)));terminal_snapshots_[i]=snapshot;
    }
    mailbox_->publish({generation_,++serial_[i],i,cursor_[i],std::move(snapshot),terminal_results_[i]});
}
void SimulationWorker::tick(){
    try {
        bool active=false;
        for(std::size_t i=0;i<2;++i)if(sessions_[i]){
            auto& s=*sessions_[i];if(s.terminal())continue;
            if(s.remote()&&s.paused()){active=true;auto status=s.maintenance();if(auto* e=std::get_if<Error>(&status)){fail(e->message);return;}cursor_[i]=s.now();publish(i);continue;}
            if(s.paused())continue;
            active=true;
            if(s.remote()){
                for(std::size_t n=0;n<64&&!s.terminal()&&!s.paused();++n){
                    if(QThread::currentThread()->isInterruptionRequested()){shutdown();return;}
                    auto status=s.advance();if(auto* e=std::get_if<Error>(&status)){fail(e->message);return;}
                }
                cursor_[i]=s.now();publish(i);continue;
            }
            const double target=anchor_[i]+static_cast<double>(elapsed_.elapsed())/1000.0*speed_;
            for(std::size_t n=0;n<64&&!s.terminal();++n){
                if(QThread::currentThread()->isInterruptionRequested()){shutdown();return;}
                const auto next=s.nextActionTime();if(next&&*next>target)break;
                auto status=s.advance();if(auto* e=std::get_if<Error>(&status)){fail(e->message);return;}
            }
            cursor_[i]=s.terminal()?s.now():std::max(s.now(),std::min(target,s.nextActionTime().value_or(s.now())));
            publish(i);
        }
        if(!active&&timer_)timer_->stop();
    }catch(const std::exception& e){fail(e.what());}
}
void SimulationWorker::pause(std::uint64_t g){if(g!=generation_)return;bool remote=false;for(const auto& s:sessions_)remote|=s&&s->remote();if(timer_&&!remote)timer_->stop();for(std::size_t i=0;i<2;++i)if(sessions_[i]){sessions_[i]->pause();publish(i);}}
void SimulationWorker::resume(std::uint64_t g){if(g!=generation_)return;for(auto& s:sessions_)if(s)s->resume();anchor();if(timer_)timer_->start();}
void SimulationWorker::step(std::uint64_t g){if(g!=generation_)return;pause(g);for(std::size_t i=0;i<2;++i)if(sessions_[i]&&!sessions_[i]->terminal()){if(sessions_[i]->remote()&&!sessions_[i]->paused())continue;auto status=sessions_[i]->singleStep();if(auto* e=std::get_if<Error>(&status)){fail(e->message);return;}cursor_[i]=sessions_[i]->now();publish(i);if(sessions_[i]->remote()&&!sessions_[i]->paused()&&timer_)timer_->start();}anchor();}
void SimulationWorker::cancel(std::uint64_t g){if(g!=generation_)return;if(timer_)timer_->stop();for(std::size_t i=0;i<2;++i)if(sessions_[i]){if(!sessions_[i]->terminal()){auto status=sessions_[i]->cancel();if(auto* e=std::get_if<Error>(&status)){fail(e->message);return;}}cursor_[i]=sessions_[i]->now();publish(i);}}
void SimulationWorker::reset(std::uint64_t g){if(timer_)timer_->stop();for(auto& s:sessions_){if(s&&!s->terminal())s->cancel();s.reset();}terminal_snapshots_={};terminal_results_={};generation_=g;cursor_={};anchor_={};serial_={};}
void SimulationWorker::setSpeed(std::uint64_t g,double speed){if(g!=generation_||!std::isfinite(speed)||speed<=0||speed>200)return;for(const auto& s:sessions_)if(s&&s->remote())return;speed_=speed;anchor();}
void SimulationWorker::shutdown(){if(timer_)timer_->stop();for(auto& s:sessions_)if(s&&!s->terminal())s->cancel();}
} // namespace smartelevator
