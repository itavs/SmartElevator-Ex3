#include "json.hpp"
#include "smartelevator/output_csv.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <iostream>
using namespace smartelevator;
namespace {
unsigned assertions = 0;
void check(bool v, const char *text) {
    ++assertions;
    if (!v)
        throw std::runtime_error(text);
}
template <class T> T take(std::variant<T, Error> v) {
    if (auto *e = std::get_if<Error>(&v))
        throw std::runtime_error(e->message);
    return std::get<T>(std::move(v));
}
void good(Result<void> r) {
    if (auto *e = std::get_if<Error>(&r))
        throw std::runtime_error(e->message);
}
std::string config() {
    return R"({"seed":73129,"building":{"name":"Controlled remote fixture","floors":{"min":0,"max":2},"elevators":[{"id":"A","floors":{"min":0,"max":2},"initial_floor":0,"max_weight_kg":500,"max_persons":5,"door_open_s":0,"door_close_s":0,"max_speed_floors_per_s":1,"acceleration_floors_per_s2":1,"boarding_time_s":{"mean":1,"std":0,"min":0}}]}})";
}
struct Control {
    double now = 0, setup_delay = 0, observation_delay = 0;
    std::vector<double> delays{0};
    std::vector<OnlineRequest> submitted;
    std::vector<std::vector<ElevatorState>> captures;
    unsigned observation_acks = 0, fail_observation = 0;
    std::vector<unsigned> ack_at_submit;
    bool fail_configuration = false, bad_response = false, stopped = false;
};
// Deterministic completion timing; allocation itself uses the unchanged real core.
class ControlledEndpoint final : public AllocationEndpoint {
  public:
    explicit ControlledEndpoint(std::shared_ptr<Control> c)
        : control(c), adapter(AllocationPolicy::estimated_destination, {4, 64, 64, 8192, 128}) {}
    bool remote() const override { return true; }
    bool ready() const override { return configured; }
    Result<void> configure(const SimulationConfig &c, std::string) override {
        auto r = adapter.configure(c);
        if (auto *e = std::get_if<Error>(&r))
            return *e;
        configured = true;
        set(control->fail_configuration ? EndpointKind::failed : EndpointKind::configured,
            control->setup_delay);
        return std::monostate{};
    }
    Result<void> observations(std::vector<ElevatorState> states) override {
        control->captures.push_back(states);
        for (const auto &s : states) {
            auto r = adapter.observe(s);
            if (auto *e = std::get_if<Error>(&r))
                return *e;
        }
        set(control->fail_observation == control->captures.size() ? EndpointKind::failed
                                                                  : EndpointKind::observations,
            control->observation_delay);
        return std::monostate{};
    }
    Result<void> submit(OnlineRequest r) override {
        control->ack_at_submit.push_back(control->observation_acks);
        control->submitted.push_back(r);
        auto allocated = adapter.submit(r);
        if (auto *e = std::get_if<Error>(&allocated))
            return *e;
        auto response = take(adapter.poll());
        if (control->bad_response)
            response->request_id = "Mismatched";
        set(EndpointKind::response,
            control->delays[std::min(control->submitted.size() - 1, control->delays.size() - 1)]);
        event->response = std::move(response);
        return std::monostate{};
    }
    Result<EndpointSample> sample() override {
        EndpointSample s{control->now, std::nullopt};
        if (!control->stopped && event && event->received_mono <= control->now) {
            s.completion = std::move(event);
            event.reset();
            if (s.completion->kind == EndpointKind::observations)
                ++control->observation_acks;
        }
        return s;
    }
    Result<void> close() override {
        set(EndpointKind::closed, 0);
        return std::monostate{};
    }
    void stop() noexcept override { control->stopped = true; }

  private:
    void set(EndpointKind kind, double delay) {
        event = EndpointEvent{kind, control->now + delay, std::nullopt,
                              kind == EndpointKind::failed
                                  ? std::optional<Error>{{ErrorCode::io, "Controlled remote failure"}}
                                  : std::nullopt};
    }
    std::shared_ptr<Control> control;
    LocalAllocationAdapter adapter;
    bool configured = false;
    std::optional<EndpointEvent> event;
};
std::unique_ptr<RunSession> prepare(std::shared_ptr<Control> c, std::vector<Request> r = {{"R1", 0, 0, 1}},
                                    RunSettings settings = {70}, std::string raw = config()) {
    auto s =
        take(RunSession::prepareRemote(std::move(raw), r, settings, std::make_unique<ControlledEndpoint>(c)));
    s->resume();
    return s;
}
void pump(RunSession &s, Control &c, double time, unsigned actions = 100) {
    c.now = time;
    for (unsigned n = 0; n < actions && !s.terminal() && !s.paused(); ++n)
        good(s.advance());
}
void finish(RunSession &s, Control &c) {
    for (unsigned n = 0; n < 1000 && !s.terminal(); ++n)
        pump(s, c, c.now + 0.25);
    check(s.terminal(), "Controlled run terminates");
}
const RecordedEvent &event(const RunResult &r, EventKind kind, const std::string &id) {
    for (const auto &e : r.journal.records())
        if (e.kind == kind && e.attempt_id == id)
            return e;
    throw std::runtime_error("Required event missing");
}
void success() {
    for (double delay : {0.0, 0.25, 4.0}) {
        auto c = std::make_shared<Control>();
        c->delays = {delay};
        auto s = prepare(c);
        pump(*s, *c, 0);
        if (delay > 0) {
            check(c->submitted.size() == 1, "Exactly one request submitted");
            check(s->now() == 0, "No invented zero-delay response");
        }
        finish(*s, *c);
        const auto &r = *s->finalResult();
        check(r.outcome == RunOutcome::completed, "Remote physical run completed");
        check(r.evaluation.originals == 1 && r.evaluation.completed == 1, "Fixed original cohort evaluated");
        check(event(r, EventKind::remote_response_received, "R1").occurred_s == delay,
              "Measured receipt uses controlled timestamp");
        check(event(r, EventKind::destination_complete, "R1").occurred_s == delay + 3,
              "Call-to-destination includes communication");
        check(*r.evaluation.total_s == delay + 3, "Original call clock unchanged");
        for (const auto &e : r.journal.records())
            check(e.kind != EventKind::allocation_computed, "No invented remote computation timestamp");
        const auto csv = take(outputCsv(r));
        check(csv.find("ASSIGN,0") != std::string::npos, "External ASSIGN retains original creation time");
        auto mislabelled = r;
        mislabelled.remote = false;
        check(std::holds_alternative<Error>(outputCsv(mislabelled)),
              "Exporter requires truthful remote provenance");
        auto early = take(r.journal.observedThrough(delay > 0 ? delay / 2 : 0));
        if (delay > 0)
            for (const auto &e : early)
                check(e.kind != EventKind::remote_response_received,
                      "Creation-time ASSIGN does not expose receipt before cutoff");
        check(c->captures.size() >= 3, "Initial, pre-request, post-plan snapshots");
        check(c->captures[2][0].queue == std::vector<Floor>({0, 1}),
              "Actual accepted plan is present in post-plan snapshot");
        check(c->captures[0][0].time_s == c->captures[1][0].time_s,
              "Genuinely fresh identical captures supported");
        check(c->ack_at_submit[0] == 2, "Initial and pre-request ACK required");
    }
}
void timingAndOrdering() {
    auto multi = std::make_shared<Control>();
    auto json = nlohmann::json::parse(config());
    auto car = json["building"]["elevators"][0];
    car["id"] = "B";
    car["initial_floor"] = 2;
    json["building"]["elevators"].push_back(car);
    auto fleet = prepare(multi, {{"R1", 0, 0, 1}}, {70}, json.dump());
    pump(*fleet, *multi, 0);
    finish(*fleet, *multi);
    for (const auto &batch : multi->captures)
        check(batch.size() == 2 && batch[0].elevator_id == "A" && batch[1].elevator_id == "B",
              "Every actual plan capture includes every configured elevator");
    check(fleet->finalResult()->registry.attempts().at("R1").elevator == "A",
          "Same permitted history preserves real ETD choice");
    auto c = std::make_shared<Control>();
    c->delays = {0, 2, 0};
    auto s = prepare(c, {{"R1", 0, 0, 1}, {"R2", 1000, 0, 1}, {"R3", 3000, 0, 1}});
    pump(*s, *c, 0);
    pump(*s, *c, 1);
    check(c->submitted.size() == 2, "Future third original remains private");
    pump(*s, *c, 2);
    check(s->snapshot().index() == 0, "Physical snapshot remains available during wait");
    check(take(s->snapshot()).elevators[0].motion.has_value(),
          "Actual physical movement continues during response wait");
    pump(*s, *c, 3);
    finish(*s, *c);
    const auto &r = *s->finalResult();
    check(event(r, EventKind::remote_response_received, "R2").observed_s == 3, "Second receipt boundary");
    const auto &records = r.journal.records();
    std::size_t physical = 0, release = 0, response = 0;
    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto &e = records[i];
        if (e.kind == EventKind::destination_complete && e.attempt_id == "R1")
            physical = i;
        if (e.kind == EventKind::request_released && e.attempt_id == "R3")
            release = i;
        if (e.kind == EventKind::remote_response_received && e.attempt_id == "R2")
            response = i;
    }
    check(records[physical].occurred_s == 3 && records[release].occurred_s == 3,
          "Physical and original release equal receipt");
    check(physical < release && release < response, "Equal time: physical, original, then remote receipt");
    bool queues = false;
    for (const auto &batch : c->captures)
        if (batch[0].time_s == 3 && batch[0].queue == std::vector<Floor>({1, 0, 1}))
            queues = true;
    check(queues, "Complete accepted queue preserves duplicate stops and ordering");
    check(c->submitted.size() == 3 && c->ack_at_submit[1] >= 4 && c->ack_at_submit[2] >= 6,
          "Every next Request follows post-plan and pre-request ACKs");
    double observed = 0;
    for (const auto &e : records) {
        check(e.observed_s >= observed, "Evidence monotonicity");
        observed = e.observed_s;
    }
    auto late = std::make_shared<Control>();
    late->delays = {2};
    auto delayed = prepare(late);
    pump(*delayed, *late, 0);
    pump(*delayed, *late, 100);
    finish(*delayed, *late);
    check(event(*delayed->finalResult(), EventKind::remote_response_received, "R1").occurred_s == 2,
          "Delayed GUI/coordinator processing does not move receipt to 100");
    auto setup = std::make_shared<Control>();
    setup->setup_delay = 5;
    auto prepared = prepare(setup);
    pump(*prepared, *setup, 4);
    check(prepared->now() == 0 && setup->submitted.empty(), "Setup outside passenger virtual time");
    pump(*prepared, *setup, 5);
    finish(*prepared, *setup);
    check(prepared->finalResult()->setup_elapsed_s == 5, "Setup measured separately");
    auto sync = std::make_shared<Control>();
    sync->observation_delay = 1;
    auto synchronized = prepare(sync);
    pump(*synchronized, *sync, 0);
    pump(*synchronized, *sync, 1);
    check(sync->submitted.empty(), "No Request before initial and pre-request ACKs");
    pump(*synchronized, *sync, 2);
    check(sync->submitted.size() == 1, "One admitted decision after observation barrier");
    pump(*synchronized, *sync, 3);
    finish(*synchronized, *sync);
    check(synchronized->finalResult()->communication_delay_s >= 2,
          "Pre- and post-plan observation delivery count as live delay");
    check(event(*synchronized->finalResult(), EventKind::boarding_complete, "R1").occurred_s == 2,
          "Passenger service continues while post-plan ACK is outstanding");
}
void failureAndControls() {
    {
        auto c = std::make_shared<Control>();
        c->fail_observation = 3;
        auto s = prepare(c, {{"R1", 0, 0, 1}, {"R2", 0, 0, 1}});
        pump(*s, *c, 0);
        check(s->terminal() && c->submitted.size() == 1,
              "Failed post-plan ACK never authorizes second queued Request");
        check(s->finalResult()->evaluation.originals == 2 && !s->finalResult()->evaluation.total_s,
              "Queued original cannot disappear from evaluation");
    }
    for (unsigned variant = 0; variant < 5; ++variant) {
        auto c = std::make_shared<Control>();
        if (variant == 0)
            c->fail_configuration = true;
        if (variant == 1)
            c->fail_observation = 1;
        if (variant == 2)
            c->fail_observation = 3;
        if (variant == 3)
            c->bad_response = true;
        auto settings = RunSettings{70};
        if (variant == 4)
            settings.max_stops = 1;
        auto s = prepare(c, {{"R1", 0, 0, 1}}, settings);
        pump(*s, *c, 0);
        finish(*s, *c);
        const auto &r = *s->finalResult();
        check(r.outcome == RunOutcome::failed && !r.evaluation.total_s,
              "Failure never becomes complete score");
        check(r.evaluation.originals == 1, "Failure retains original cohort");
        check(std::holds_alternative<Error>(outputCsv(r)), "Failed run rejects CSV");
        if (variant == 2 || variant == 4)
            check(r.pending_response.has_value(), "Final Response retained across later failure");
    }
    auto c = std::make_shared<Control>();
    c->delays = {2};
    auto cutoff = prepare(c, {{"R1", 0, 0, 1}}, RunSettings{70, 1000000, 100000, 200000, 1e9, 1});
    pump(*cutoff, *c, 0);
    pump(*cutoff, *c, 2);
    check(cutoff->terminal() && cutoff->finalResult()->outcome == RunOutcome::cutoff && cutoff->now() == 1,
          "Cutoff prevents late response application");
    check(!cutoff->finalResult()->registry.attempts().at("R1").elevator,
          "No retroactive assignment at cutoff");
    auto cancel_control = std::make_shared<Control>();
    cancel_control->delays = {10};
    auto cancelled = prepare(cancel_control);
    pump(*cancelled, *cancel_control, 0);
    good(cancelled->cancel());
    cancel_control->now = 20;
    check(cancelled->finalResult()->outcome == RunOutcome::cancelled &&
              !cancelled->finalResult()->registry.attempts().at("R1").elevator,
          "Late cancelled response not accepted");
    check(cancel_control->stopped, "Cancellation reaches transport ownership boundary");
    auto received=std::make_shared<Control>();received->delays={1};auto retained=prepare(received);pump(*retained,*received,0);received->now=1;good(retained->cancel());
    check(retained->finalResult()->pending_response&& !retained->finalResult()->registry.attempts().at("R1").elevator,"Cancellation retains an already received choice without accepting/applying its assignment");
    check(retained->finalResult()->pending_response_monotonic_s==1&&retained->finalResult()->pending_response_virtual_s==1,"Unapplied cancellation receipt timing is preserved privately");
    auto p = std::make_shared<Control>();
    p->delays = {2};
    auto paused = prepare(p);
    pump(*paused, *p, 0);
    paused->pause();
    check(!paused->paused() && take(paused->snapshot()).pause_pending, "Pause pending visible");
    pump(*paused, *p, 2);
    check(paused->paused() && !take(paused->snapshot()).pause_pending,
          "Pause effective only after plan/ACK safe boundary");
    p->now = 10;
    good(paused->singleStep());
    pump(*paused, *p, 11);
    check(paused->paused(), "Remote step returns to safe pause");
    paused->resume();
    finish(*paused, *p);
    auto regression = std::make_shared<Control>();
    regression->delays = {10};
    auto regressed = prepare(regression);
    pump(*regressed, *regression, 0);
    pump(*regressed, *regression, 1);
    pump(*regressed, *regression, 0);
    check(regressed->finalResult()->outcome == RunOutcome::failed, "Regressing monotonic clock fails");
    auto domain = std::make_shared<Control>();
    domain->delays = {10};
    auto bounded = prepare(domain, {{"R1", 0, 0, 1}}, RunSettings{70, 1000, 64, 128, 5});
    pump(*bounded, *domain, 0);
    pump(*bounded, *domain, 10);
    check(bounded->finalResult()->outcome == RunOutcome::failed &&
              !bounded->finalResult()->evaluation.total_s,
          "Network delay outside virtual domain fails explicitly");
    auto oversized = std::make_shared<Control>();
    std::vector<Request> requests(65, {"R", 0, 0, 1});
    auto rejected =
        RunSession::prepareRemote(config(), requests, {70}, std::make_unique<ControlledEndpoint>(oversized));
    check(std::holds_alternative<Error>(rejected),
          "Embedded history admission is explicit, never truncation");
    auto maintained = std::make_shared<Control>();
    maintained->delays = {2};
    auto frozen = prepare(maintained);
    pump(*frozen, *maintained, 0);
    frozen->pause();
    pump(*frozen, *maintained, 2);
    const double frozen_time = frozen->now();
    for (double mono : {4.0, 6.0, 8.0}) {
        maintained->now = mono;
        good(frozen->maintenance());
        good(frozen->maintenance());
        check(frozen->paused() && frozen->now() == frozen_time,
              "Paused fresh-observation maintenance never advances virtual time");
    }
    check(maintained->captures.back()[0].time_s == frozen_time,
          "Paused snapshots freshly capture frozen authoritative time");
    maintained->observation_delay = 1;
    maintained->now = 10;
    good(frozen->maintenance());
    frozen->resume();
    check(frozen->paused(), "Resume waits for outstanding maintenance ACK");
    maintained->now = 11;
    good(frozen->maintenance());
    check(!frozen->paused() && frozen->now() == frozen_time,
          "Resume excludes effective pause/maintenance duration");
    good(frozen->cancel());
    auto stepped = std::make_shared<Control>();
    stepped->delays = {2};
    auto step = prepare(stepped);
    pump(*step, *stepped, 0);
    step->pause();
    pump(*step, *stepped, 2);
    stepped->observation_delay = 1;
    stepped->now = 4;
    good(step->maintenance());
    good(step->singleStep());
    step->resume();
    check(step->paused() && take(step->snapshot()).pause_pending,
          "Step is still pending while paused maintenance ACK is outstanding");
    stepped->now = 5;
    good(step->maintenance());
    pump(*step, *stepped, 6);
    check(step->paused() && !take(step->snapshot()).pause_pending && step->now() > 2,
          "Step reaches a causal physical boundary before reporting effective pause");
    step->resume();
    finish(*step, *stepped);
    check(step->finalResult()->outcome == RunOutcome::completed,
          "Resume after safe step does not get stuck paused");
}
} // namespace
int main() {
    try {
        success();
        timingAndOrdering();
        failureAndControls();
        std::cout << assertions << " deterministic remote timing/physics/evidence assertions passed\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
