#include "trace_window.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <QAbstractTableModel>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDeadlineTimer>
#include <QDir>
#include <QHeaderView>
#include <QHostAddress>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QStandardPaths>
#include <QTableView>
#include <QTextStream>
#include <QTimer>
#include <QUdpSocket>
#include <QUuid>
#include <QVBoxLayout>
#include <algorithm>
#include <future>

namespace smartelevator {
namespace {
constexpr int maxPacket = 8192, maxRecords = 16384, maxBytes = 8 * 1024 * 1024;
QString str(const std::string &value) { return QString::fromStdString(value); }
QString json(const QJsonObject &object) {
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
QString e(const QString &value) { return value.toHtmlEscaped(); }
QString now() { return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs); }
QJsonObject only(const QJsonObject &input, const QStringList &keys) {
    QJsonObject out;
    for (const auto &key : keys)
        if (input.contains(key))
            out.insert(key, input.value(key));
    return out;
}
// Only simulation inputs enter the report. Free-text address, metadata and provisioning stay private.
QJsonObject publicConfig(const QJsonObject &config) {
    if (config.isEmpty())
        return {};
    auto building = config.value("building").toObject();
    auto clean = only(building, {"floors"});
    QJsonArray cars;
    for (const auto &car : building.value("elevators").toArray()) {
        auto spec = only(car.toObject(),
                         {"id", "floors", "initial_floor", "max_weight_kg", "max_persons", "door_open_s",
                          "door_close_s", "max_speed_floors_per_s", "acceleration_floors_per_s2"});
        spec["boarding_time_s"] = only(car.toObject()["boarding_time_s"].toObject(), {"mean", "std", "min"});
        cars.append(spec);
    }
    clean["elevators"] = cars;
    return {{"seed", config.value("seed")}, {"building", clean}};
}
const QMap<QString, QStringList> fields{
    {"hello", {"chip", "firmware", "idf", "elf_sha256"}},
    {"begin", {"src", "dst", "time_s"}},
    {"observation",
     {"elevator_id", "floor", "time_s", "persons", "load_kg", "queue_size", "shadow_request_id", "shadow_src",
      "shadow_dst"}},
    {"queue_stop", {"elevator_id", "index", "floor"}},
    {"leg",
     {"elevator_id", "phase", "from", "to", "travel_s", "door_open_s", "service_s", "door_close_s",
      "subtotal_s"}},
    {"candidate", {"elevator_id", "eligible", "reason", "full", "risk", "score_s", "leading"}},
    {"decision", {"elevator_id", "reason", "retained"}},
    {"rejected", {"reason"}},
    {"end", {"duration_us", "stack_free_min_bytes", "heap_free_bytes", "heap_min_bytes"}},
    {"close", {"dropped", "normal", "sender_stack_free_min_bytes"}}};
bool validData(const QString &k, const QJsonObject &o) {
    if (!o["request_id"].isString())
        return false;
    const bool hasId = !o["request_id"].toString().isEmpty();
    auto num = [&](const char *key) { return o[key].isDouble(); };
    auto present = [&](const char *key) { return o[key].isString() && !o[key].toString().isEmpty(); };
    if (k == "hello")
        return present("chip") && present("firmware") && present("idf");
    if (k == "close")
        return o["dropped"].toInteger(-1) >= 0 && o["normal"].isBool();
    if (k == "begin")
        return hasId ? (num("src") && num("dst") && num("time_s")) : !o.contains("src");
    if (k == "end")
        return (o["duration_us"].isNull() || o["duration_us"].toInteger(-1) >= 0) &&
               num("stack_free_min_bytes") && num("heap_free_bytes") && num("heap_min_bytes");
    if (k == "rejected")
        return present("reason");
    if (!hasId || !present("elevator_id"))
        return false;
    if (k == "observation")
        return num("floor") && num("time_s") && num("queue_size") &&
               (num("load_kg") || o["load_kg"].isNull()) && (num("persons") || o["persons"].isNull()) &&
               (o["shadow_request_id"].isNull() || present("shadow_request_id"));
    if (k == "leg")
        return present("phase") && num("from") && num("to") && num("travel_s") && num("door_open_s") &&
               num("service_s") && num("door_close_s") && num("subtotal_s");
    if (k == "queue_stop")
        return num("index") && num("floor");
    if (k == "candidate")
        return present("reason") && o["eligible"].isBool() &&
               (!o["eligible"].toBool() ||
                (num("score_s") && o["leading"].isBool() && o["risk"].isBool() && o["full"].isBool()));
    return k == "decision" && present("reason") && o["retained"].isBool();
}
struct Row {
    qint64 seq;
    QString time, kind, request, car, details;
    QJsonObject record;
};
class Model final : public QAbstractTableModel {
  public:
    QVector<Row> rows;
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : rows.size(); }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 6; }
    QVariant headerData(int n, Qt::Orientation orientation, int role) const override {
        static const QStringList headers{"Seq",     "Received (UTC)", "Event",
                                         "Request", "Elevator",       "Device evidence"};
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
            return headers.value(n);
        return QAbstractTableModel::headerData(n, orientation, role);
    }
    QVariant data(const QModelIndex &idx, int role) const override {
        if (!idx.isValid())
            return {};
        const auto &r = rows.at(idx.row());
        if (role == Qt::ToolTipRole)
            return r.details;
        if (role != Qt::DisplayRole)
            return {};
        switch (idx.column()) {
        case 0:
            return r.seq;
        case 1:
            return r.time;
        case 2:
            return r.kind;
        case 3:
            return r.request;
        case 4:
            return r.car;
        default:
            return r.details;
        }
    }
    void add(Row row) {
        beginInsertRows({}, rows.size(), rows.size());
        rows.push_back(std::move(row));
        endInsertRows();
    }
};
class Filter final : public QSortFilterProxyModel {
  public:
    QString query, kind;
    void update(QString text, QString type) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        query = text.trimmed();
        kind = type;
        endFilterChange();
#else
        query = text.trimmed();
        kind = type;
        invalidateFilter();
#endif
    }

  protected:
    bool filterAcceptsRow(int n, const QModelIndex &) const override {
        auto &r = static_cast<Model *>(sourceModel())->rows[n];
        return (kind.isEmpty() || kind == r.kind) &&
               (query.isEmpty() || r.request.contains(query, Qt::CaseInsensitive) ||
                r.car.contains(query, Qt::CaseInsensitive) || r.kind.contains(query, Qt::CaseInsensitive) ||
                r.details.contains(query, Qt::CaseInsensitive));
    }
};
QString details(const QJsonObject &obj) {
    QStringList list;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const auto v = it.value();
        QString t = v.isNull() ? "unknown" : v.toVariant().toString();
        list << it.key() + "=" + t;
    }
    return list.join("   ");
}
QJsonObject stats(QVector<double> values) {
    if (values.isEmpty())
        return {{"count", 0}};
    std::sort(values.begin(), values.end());
    const auto n = values.size();
    return {{"count", n},
            {"min", values.first()},
            {"median", (values[(n - 1) / 2] + values[n / 2]) / 2},
            {"max", values.last()}};
}
QString outcome(RunOutcome o) {
    switch (o) {
    case RunOutcome::completed:
        return "Completed";
    case RunOutcome::failed:
        return "Failed";
    case RunOutcome::cancelled:
        return "Cancelled";
    case RunOutcome::cutoff:
        return "Cutoff";
    case RunOutcome::quiescent:
        return "Quiescent";
    }
    return "Unknown";
}
struct Report {
    QString folder, session, started, ended, status, receiverError;
    QJsonObject config, scenario;
    QJsonArray rtts;
    QVector<Row> rows;
    std::shared_ptr<const RunResult> result;
    int invalid = 0, overflow = 0, duplicates = 0;
};
struct SaveResult {
    QString path, error;
    bool intact = false;
};
bool writeFile(const QString &path, const QByteArray &bytes) {
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}
QString safeStatus(QString s) {
    static const QRegularExpression endpoint(R"(\b(?:\d{1,3}\.){3}\d{1,3}(?::\d+)?\b)");
    static const QRegularExpression path(R"([a-zA-Z]:[\\/][^\r\n]*)");
    return s.replace(endpoint, "[address omitted]").replace(path, "[path omitted]");
}
QString cell(const QString &s) { return "<td>" + e(s) + "</td>"; }
// Validate the shape and provenance of the emitted computation. Scores and
// travel times come exclusively from the device, including for equal scores.
bool freshDecisionEvidence(const QVector<const Row*>& body,const QJsonObject& request,
                           const QJsonArray& fleet,const QString& selected) {
    qsizetype pos=0;
    auto consume=[&](const QString& kind,const QString& car) -> const QJsonObject* {
        if(pos>=body.size() || body[pos]->kind!=kind || body[pos]->car!=car)return nullptr;
        return &body[pos++]->record;
    };
    QString leader;
    for(const auto& configured:fleet){
        const QString car=configured.toObject()["id"].toString();
        const auto* obs=consume("observation",car);
        if(!obs)return false;
        const auto n=obs->value("queue_size").toInteger(-1);
        if(n<0 || n>body.size()-pos)return false;
        QVector<QJsonValue> stops;
        for(qint64 i=0;i<n;++i){
            const auto* stop=consume("queue_stop",car);
            if(!stop || stop->value("index").toInteger(-1)!=i)return false;
            stops.push_back(stop->value("floor"));
        }
        if(const auto* excluded=consume("candidate",car)){
            if(excluded->value("eligible").toBool())return false;
            continue;
        }
        auto floor=obs->value("floor");
        QJsonValue subtotal;
        auto leg=[&](const QString& phase,const QJsonValue& destination){
            const auto* trace=consume("leg",car);
            if(!trace || trace->value("phase")!=phase || trace->value("from")!=floor ||
               trace->value("to")!=destination)return false;
            floor=destination;
            subtotal=trace->value("subtotal_s");
            return true;
        };
        for(const auto& stop:stops)if(!leg("queue",stop))return false;
        if(!obs->value("shadow_request_id").isNull() &&
           (!leg("shadow",obs->value("shadow_src")) || !leg("shadow",obs->value("shadow_dst"))))return false;
        if(!leg("pickup",request.value("src")) || !leg("destination",request.value("dst")))return false;
        const auto* candidate=consume("candidate",car);
        if(!candidate || !candidate->value("eligible").toBool() || candidate->value("score_s")!=subtotal)return false;
        if(candidate->value("leading").toBool())leader=car;
    }
    return !fleet.isEmpty() && pos==body.size() && leader==selected;
}
QStringList requestEvidenceIssues(const QVector<Row>& rows,const QJsonArray& fleet) {
    QStringList issues;
    const Row* begin=nullptr;
    const Row* decision=nullptr;
    bool rejected=false;
    QVector<const Row*> body;
    QHash<QString,QString> retained;
    for(qsizetype i=0;i<rows.size();++i){
        const auto& row=rows[i];
        if(row.kind=="hello" || row.kind=="close"){
            if(begin || (row.kind=="hello" ? i!=0 : i+1!=rows.size()))
                issues<<"Unexpected session boundary in device record sequence";
            continue;
        }
        if(row.kind=="begin"){
            if(begin)issues<<"Missing end record for "+begin->request;
            begin=&row; decision=nullptr; rejected=false; body.clear();continue;
        }
        if(!begin || row.request!=begin->request){
            issues<<"Device record outside its request interval: "+row.request;continue;
        }
        if(row.kind=="decision"){
            if(decision || rejected)issues<<"Unexpected decision order for "+row.request;
            decision=&row;
            if(row.record["retained"].toBool()){
                if(!body.isEmpty() || retained.value(row.request)!=row.car)
                    issues<<"Replay lacks its matching original device decision: "+row.request;
            }else{
                if(retained.contains(row.request) || !freshDecisionEvidence(body,begin->record,fleet,row.car))
                    issues<<"Missing or inconsistent candidate calculations for "+row.request;
                retained.insert(row.request,row.car);
            }
        }else if(row.kind=="rejected"){
            if(rejected)issues<<"Duplicate rejection for "+row.request;
            rejected=true; // A final choice can precede a later protocol/storage rejection.
        }else if(row.kind=="end"){
            if(!decision && !rejected)issues<<"Missing decision or rejection for "+row.request;
            if(decision && !row.record["duration_us"].isDouble())
                issues<<"Missing device allocation duration for "+row.request;
            begin=nullptr;
        }else{
            if(decision || rejected)issues<<"Late calculation after request outcome: "+row.request;
            body.append(&row);
        }
    }
    if(begin)issues<<"Missing end record for "+begin->request;
    return issues;
}
SaveResult writeReport(Report r) {
    if (r.folder.isEmpty())
        return {{}, "Could not create the private run directory"};
    std::sort(r.rows.begin(), r.rows.end(), [](const Row &a, const Row &b) { return a.seq < b.seq; });
    QStringList issues=requestEvidenceIssues(r.rows,r.config["building"].toObject()["elevators"].toArray());
    QJsonObject hardware;
    QHash<QString, int> began, ended, choices;
    QHash<QString, QString> deviceChoices;
    QJsonObject footerFields;
    QJsonArray passengers, attempts;
    QVector<double> deviceTimes, roundTrips, stack, heap, minimumHeap;
    QByteArray lines;
    QString evidenceRows, tripRows, timingRows, attemptRows;
    qint64 highest = 0, drops = 0;
    bool footer = false;
    QSet<QString> expected,received,timed,released;
    for (const auto &row : r.rows) {
        highest = row.seq;
        const auto &obj = row.record;
        lines += QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
        if (row.kind == "hello")
            hardware = only(obj, fields["hello"]);
        if (row.kind == "begin")
            ++began[row.request];
        if (row.kind == "end") {
            ++ended[row.request];
            if (obj["duration_us"].isDouble())
                deviceTimes.push_back(obj["duration_us"].toDouble());
            stack.push_back(obj["stack_free_min_bytes"].toDouble());
            heap.push_back(obj["heap_free_bytes"].toDouble());
            minimumHeap.push_back(obj["heap_min_bytes"].toDouble());
        }
        if (row.kind == "decision" || row.kind == "rejected")
            ++choices[row.request];
        if (row.kind == "decision") {
            if (deviceChoices.contains(row.request) && deviceChoices.value(row.request) != row.car)
                issues << "Conflicting device decisions for " + row.request;
            deviceChoices.insert(row.request, row.car);
        }
        if (row.kind == "close") {
            footer = true;
            drops = obj["dropped"].toInteger();
            footerFields = only(obj, fields["close"]);
        }
        evidenceRows += "<tr>" + cell(QString::number(row.seq)) + cell(row.time) + cell(row.request) +
                        cell(row.kind) + cell(row.car) + cell(row.details) + "</tr>";
    }
    const auto missing = highest - r.rows.size();
    if (r.rows.isEmpty())
        issues << "No device diagnostics were received";
    if (hardware.isEmpty())
        issues << "Device identification missing";
    if (!footer || (!r.rows.isEmpty() && r.rows.back().kind != "close"))
        issues << "Final device footer missing or out of order";
    if (missing)
        issues << QString("%1 sequence number(s) missing").arg(missing);
    if (drops)
        issues << QString("Device reported %1 lost record(s)").arg(drops);
    if (r.overflow)
        issues << QString("PC storage limit reached; %1 datagrams omitted").arg(r.overflow);
    if (r.invalid)
        issues << QString("%1 malformed datagram(s)").arg(r.invalid);
    if (!r.receiverError.isEmpty())
        issues << r.receiverError;
    if (r.result) {
        const auto &result = *r.result;
        r.status = outcome(result.outcome);
        for (const auto &trip : result.registry.trips()) {
            auto id = str(trip.original.request_id);
            QJsonObject t{{"original", id},
                          {"call_ms", qint64(trip.original.time_ms)},
                          {"src", qint64(trip.original.src)},
                          {"dst", qint64(trip.original.dst)},
                          {"infeasible", trip.infeasible}};
            t["destination_s"] = trip.destination_s ? QJsonValue(*trip.destination_s) : QJsonValue::Null;
            t["exit_s"] = trip.exit_s ? QJsonValue(*trip.exit_s) : QJsonValue::Null;
            passengers.append(t);
            tripRows += "<tr>" + cell(id) + cell(QString::number(trip.original.src)) +
                        cell(QString::number(trip.original.dst)) +
                        cell(trip.destination_s ? QString::number(*trip.destination_s, 'g', 12)
                                                : (trip.infeasible ? "Infeasible" : "Unfinished")) +
                        "</tr>";
        }
        for (const auto &entry : result.registry.attempts()) {
            const auto id = str(entry.first);
            const auto &a = entry.second;
            QJsonObject attempt{{"request_id", id},
                                {"original", str(result.registry.trips().at(a.trip).original.request_id)}};
            if (a.elevator) {
                attempt["assigned_elevator"] = str(*a.elevator);
                if (deviceChoices.value(id) != str(*a.elevator))
                    issues << "PC assignment lacks a matching device decision for " + id;
            }
            attemptRows += "<tr>" + cell(id) + cell(attempt["original"].toString()) +
                           cell(attempt["assigned_elevator"].toString("Unavailable")) + "</tr>";
            attempts.append(attempt);
        }
        for (auto &event : result.journal.records())
            if (event.kind == EventKind::request_released || event.kind == EventKind::remote_response_received) {
                const auto id=str(event.attempt_id);
                if(event.kind==EventKind::remote_response_received) {
                    expected.insert(id);
                    received.insert(id);
                } else {
                    released.insert(id);
                }
            }
    } else
        issues << "Terminal PC passenger evidence unavailable";
    for (const auto &v : r.rtts) {
        auto o = v.toObject();
        if (!o["round_trip_ms"].isDouble())
            continue;
        const auto id = o["request_id"].toString();
        expected.insert(id);
        timed.insert(id);
        auto ms = o["round_trip_ms"].toDouble();
        roundTrips.push_back(ms);
        if (o.contains("elevator_id") && deviceChoices.value(id) != o["elevator_id"].toString())
            issues << "PC response lacks a matching device decision for " + id;
        timingRows += "<tr>" + cell(id) + cell(o["elevator_id"].toString()) +
                      cell(QString::number(ms, 'g', 12)) + "</tr>";
    }
    for(const auto& id:received-timed)issues<<"Missing PC round-trip sample for "+id;
    for (auto i = began.cbegin(); i != began.cend(); ++i)
        expected.insert(i.key());
    for (auto i = ended.cbegin(); i != ended.cend(); ++i)
        expected.insert(i.key());
    for (auto i = choices.cbegin(); i != choices.cend(); ++i)
        expected.insert(i.key());
    QStringList incompleteRequests;
    for (const auto &id : expected)
        if (!began.value(id) || ended.value(id) != began.value(id) || !choices.value(id))
            incompleteRequests << id;
    incompleteRequests.sort();
    if (!incompleteRequests.isEmpty())
        issues << "Missing or incomplete request records: " + incompleteRequests.join(", ");
    // A PC release may stop before wire dispatch (infeasible, cancelled or queued).
    QStringList unconfirmed;
    for(const auto& id:released)if(!began.contains(id) && !received.contains(id))unconfirmed<<id;
    unconfirmed.sort();
    issues.removeDuplicates();
    QJsonObject summary{{"session", r.session},
                        {"started_utc", r.started},
                        {"ended_utc", r.ended},
                        {"run_status", r.status},
                        {"device_footer", footerFields},
                        {"trace_complete", issues.isEmpty()},
                        {"released_without_confirmed_device_execution",QJsonArray::fromStringList(unconfirmed)},
                        {"trace_issues", QJsonArray::fromStringList(issues)},
                        {"records", r.rows.size()},
                        {"sequence_gaps", missing},
                        {"device_drops", drops},
                        {"pc_omissions", r.overflow},
                        {"duplicate_packets", r.duplicates},
                        {"hardware", hardware},
                        {"simulation_config", r.config},
                        {"scenario", r.scenario},
                        {"passengers", passengers},
                        {"attempts", attempts},
                        {"allocator_elapsed_us", stats(deviceTimes)},
                        {"pc_request_round_trip_ms", stats(roundTrips)},
                        {"pc_round_trips", r.rtts},
                        {"main_stack_free_min_bytes", stats(stack)},
                        {"internal_free_heap_bytes", stats(heap)},
                        {"internal_minimum_heap_bytes", stats(minimumHeap)}};
    if (r.result) {
        const auto &ev = r.result->evaluation;
        summary["run_reason"] = safeStatus(str(r.result->reason));
        summary["virtual_end_s"] = r.result->finished_s;
        summary["originals"] = qint64(ev.originals);
        summary["completed"] = qint64(ev.completed);
        summary["partial_sum_s"] = ev.partial_sum_s;
        summary["objective_s"] = ev.total_s ? QJsonValue(*ev.total_s) : QJsonValue::Null;
    }
    auto metrics = [](const QVector<double> &values, const QString &unit) {
        const auto s = stats(values);
        return values.isEmpty() ? QString("No samples")
                                : QString("%1 samples · median %2 %3 · range %4–%5 %3")
                                      .arg(values.size())
                                      .arg(s["median"].toDouble())
                                      .arg(unit)
                                      .arg(s["min"].toDouble())
                                      .arg(s["max"].toDouble());
    };
    QString html =
        "<!doctype html><html lang='en'><meta charset='utf-8'><meta name='viewport' "
        "content='width=device-width,initial-scale=1'><title>ESP32 allocation report</title><style>"
        "body{font:16px/1.5 "
        "system-ui,sans-serif;color:#182736;max-width:1200px;margin:auto;padding:32px}header{background:#"
        "163546;color:white;padding:22px;border-radius:8px}h1,h2{line-height:1.2}section{overflow-x:auto}"
        "table{border-collapse:collapse;width:100%;font-size:14px}td,th{padding:7px;border-bottom:1px solid "
        "#cedbe1;text-align:left;vertical-align:top}th{background:#eaf2f3}pre{white-space:pre-wrap}.warn{"
        "color:#884300}td{overflow-wrap:anywhere}</style><header><h1>ESP32 allocation report</h1>"
        "<p>" +
        e(r.status) + " · " + e(r.started) + "</p></header><p>" + e(summary["run_reason"].toString()) +
        "</p><p class='warn'>" + e(issues.isEmpty() ? "Device trace complete" : issues.join(" · ")) +
        "</p><h2>Measurements</h2><p>Device allocator call, including trace capture: " +
        e(metrics(deviceTimes, "µs")) + ". PC request/response round trip: " + e(metrics(roundTrips, "ms")) +
        ".</p><p>Firmware: " + e(json(hardware)) +
        "</p>"
        "<p>Main-task stack headroom: " +
        e(metrics(stack, "bytes")) + ". Internal free heap: " + e(metrics(heap, "bytes")) +
        ".</p>"
        "<details><summary>Simulation and run configuration</summary><pre>" +
        e(json(r.config)) + "\n" + e(json(r.scenario)) +
        "</pre></details>"
        "<h2>Passengers</h2><p>Completed: " +
        (r.result
             ? QString("%1 / %2").arg(summary["completed"].toInteger()).arg(summary["originals"].toInteger())
             : QString("unavailable")) +
        " · Full-cohort objective: " +
        (summary["objective_s"].isDouble() ? QString::number(summary["objective_s"].toDouble()) + " s"
                                           : "unavailable") +
        "</p>"
        "<table><tr><th>Original</th><th>Source</th><th>Destination</th><th>Arrival (virtual s)</th></tr>" +
        tripRows +
        "</table>"
        "<h2>PC assignments</h2><table><tr><th>Attempt</th><th>Original</th><th>Received elevator</th></tr>" +
        attemptRows +
        "</table>"
        "<h2>PC round trips</h2><table><tr><th>Request</th><th>Elevator</th><th>Elapsed (ms)</th></tr>" +
        timingRows +
        "</table>"
        "<h2>Device calculations</h2><p>Observations describe the reported state. Leg subtotals and "
        "candidate scores are predictions. Decision records identify the selected car or retained choice. "
        "Rows follow the device sequence.</p>"
        "<section><table><tr><th>Seq</th><th>PC receipt "
        "UTC</th><th>Request</th><th>Event</th><th>Elevator</th><th>Evidence</th></tr>" +
        evidenceRows + "</table></section></html>";
    QDir d(r.folder);
    if (!writeFile(d.filePath("allocation_trace.jsonl"), lines) ||
        !writeFile(d.filePath("summary.json"), QJsonDocument(summary).toJson()) ||
        !writeFile(d.filePath("report.html"), html.toUtf8()))
        return {{}, "Could not save all report files. Check available disk space and folder permissions."};
    return {d.filePath("report.html"), {}, issues.isEmpty()};
}
} // namespace
class TraceWindow::State {
  public:
    QUdpSocket socket;
    QTimer poll, drain;
    QTableView *view = nullptr;
    Model model;
    Filter filter;
    QCheckBox *follow = nullptr;
    QLabel *state = nullptr;
    QPushButton *open = nullptr;
    Report report;
    QSet<qint64> seen;
    int bytes = 0;
    qint64 highest = 0, drops = 0, footerSequence = 0;
    bool footerReceived() const { return footerSequence>0 && footerSequence==highest && highest==seen.size(); }
    bool ending = false, saving = false, done = false;
    QString path;
    std::future<SaveResult> saveTask;
};
TraceWindow::TraceWindow(QString session, QString bindIPv4, quint16 port, QJsonObject config,
                         QJsonObject scenario, QWidget *parent, QString reportsRoot)
    : QDialog(parent, Qt::Window), s_(std::make_unique<State>()) {
    auto &s = *s_;
    setWindowTitle("ESP32 allocation trace");
    resize(1080, 580);
    setStyleSheet("QDialog{background:#0a121a;color:#e5eff4} QLabel,QCheckBox{color:#dce7ec}"
                  "QTableView{background:#111e29;alternate-background-color:#172733;color:#e5eff4;gridline-"
                  "color:#28404e;selection-background-color:#22556a}"
                  "QHeaderView::section{background:#193343;color:#e5eff4;padding:5px}");
    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel("ESP32 allocation trace");
    title->setStyleSheet("font-size:20px;font-weight:600");
    layout->addWidget(title);
    s.state = new QLabel;
    s.state->setWordWrap(true);
    s.state->setObjectName("traceStatus");
    layout->addWidget(s.state);
    auto *bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto *type = new QComboBox;
    type->addItem("All events", "");
    for (auto i = fields.cbegin(); i != fields.cend(); ++i)
        type->addItem(i.key(), i.key());
    auto *query = new QLineEdit;
    query->setPlaceholderText("Search requests, elevators or calculations");
    query->setClearButtonEnabled(true);
    query->setObjectName("traceSearch");
    auto *copy = new QPushButton("Copy selected");
    s.follow = new QCheckBox("Follow latest");
    s.follow->setChecked(true);
    s.open = new QPushButton("Open report");
    s.open->setEnabled(false);
    bar->addWidget(type);
    bar->addWidget(query, 1);
    bar->addWidget(s.follow);
    bar->addWidget(copy);
    bar->addWidget(s.open);
    s.view = new QTableView;
    s.view->setObjectName("deviceTraceTable");
    s.filter.setSourceModel(&s.model);
    s.view->setModel(&s.filter);
    s.view->setSelectionBehavior(QAbstractItemView::SelectRows);
    s.view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    s.view->setWordWrap(false);
    s.view->setAlternatingRowColors(true);
    s.view->verticalHeader()->hide();
    s.view->horizontalHeader()->setStretchLastSection(true);
    s.view->setColumnWidth(0, 55);
    s.view->setColumnWidth(1, 190);
    s.filter.sort(0);
    layout->addWidget(s.view);
    auto change = [this, type, query] { s_->filter.update(query->text(), type->currentData().toString()); };
    connect(type, &QComboBox::currentIndexChanged, this, change);
    connect(query, &QLineEdit::textChanged, this, change);
    connect(copy, &QPushButton::clicked, this, [this] {
        auto idx = s_->view->selectionModel()->selectedRows();
        std::sort(idx.begin(), idx.end(), [](const auto &a, const auto &b) { return a.row() < b.row(); });
        QStringList selected;
        for (const auto &i : idx)
            selected << json(s_->model.rows[s_->filter.mapToSource(i).row()].record);
        if (!selected.isEmpty())
            QApplication::clipboard()->setText(selected.join('\n'));
    });
    connect(s.open, &QPushButton::clicked, this, [this] {
        if (!s_->path.isEmpty())
            QDesktopServices::openUrl(QUrl::fromLocalFile(s_->path));
    });
    s.report.started = now();
    s.report.session = session;
    s.report.config = publicConfig(config);
    s.report.scenario = only(scenario, {"request_source", "count", "horizon_s", "passenger_weight_kg"});
    if (reportsRoot.isEmpty())
        reportsRoot = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                          .filePath("TraceReports");
    QDir root(reportsRoot);
    const QString folder = QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz-") +
                           QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (root.mkpath(".") && root.mkdir(folder))
        s.report.folder = root.absoluteFilePath(folder);
    QHostAddress addr(bindIPv4);
    auto ip = addr.toIPv4Address();
    bool privateAddress =
        (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8 || addr.isLoopback();
    if (addr.protocol() != QAbstractSocket::IPv4Protocol || !privateAddress ||
        !s.socket.bind(addr, port, QUdpSocket::DontShareAddress))
        s.report.receiverError =
            "Trace listener unavailable. Verify the selected private interface and UDP port.";
    s.state->setText(s.report.receiverError.isEmpty() ? "Listening for device evidence"
                                                      : s.report.receiverError);
    s.drain.setSingleShot(true);
    connect(&s.drain, &QTimer::timeout, this, &TraceWindow::save);
    connect(&s.poll, &QTimer::timeout, this, [this] {
        if (s_->saving) {
            if (s_->saveTask.valid() &&
                s_->saveTask.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                completed();
        } else {
            receive(64);
            if(s_->ending && s_->footerReceived())save();
        }
    });
    s.poll.start(20);
}
TraceWindow::~TraceWindow() { finishNow(); }
bool TraceWindow::finalized() const { return s_->done; }
quint16 TraceWindow::boundPort() const { return s_->socket.localPort(); }
QString TraceWindow::reportPath() const { return s_->path; }
void TraceWindow::setConfiguration(QJsonObject cfg) {
    if (!s_->saving && !s_->done)
        s_->report.config = publicConfig(cfg);
}
void TraceWindow::receive(int budget) {
    auto &s = *s_;
    if (s.socket.state() != QAbstractSocket::BoundState)
        return;
    const auto before = s.model.rows.size();
    for (int i = 0; i < budget && s.socket.hasPendingDatagrams(); ++i) {
        const auto length = s.socket.pendingDatagramSize();
        if (length < 0)
            break;
        QByteArray data(qMin<qint64>(maxPacket, length), Qt::Uninitialized);
        if (s.socket.readDatagram(data.data(), data.size()) < 0) {
            ++s.report.invalid;
            break;
        }
        if (length > maxPacket) {
            ++s.report.invalid;
            continue;
        }
        const auto object = QJsonDocument::fromJson(data).object();
        if (object.isEmpty()) {
            ++s.report.invalid;
            continue;
        }
        if (object.value("session").toString() != s.report.session)
            continue;
        const auto seq = object.value("seq").toInteger(-1);
        const auto kind = object.value("kind").toString();
        if (object["v"].toInteger() != 1 || seq < 1 || seq > 4294967295ll || !fields.contains(kind)) {
            ++s.report.invalid;
            continue;
        }
        if (s.seen.contains(seq)) {
            ++s.report.duplicates;
            continue;
        }
        if (s.model.rows.size() >= maxRecords || s.bytes + length > maxBytes) {
            ++s.report.overflow;
            continue;
        }
        const auto id = object["request_id"].toString();
        if (!validData(kind, object)) {
            ++s.report.invalid;
            continue;
        }
        auto values = only(object, fields.value(kind));
        auto record = values;
        record["session"] = s.report.session;
        record["seq"] = seq;
        record["v"] = 1;
        record["kind"] = kind;
        record["request_id"] = id;
        const auto time = now();
        record["pc_received_utc"] = time;
        s.bytes += data.size();
        s.seen.insert(seq);
        s.highest = qMax(s.highest, seq);
        if (kind == "close") {
            s.drops = values["dropped"].toInteger();
            s.footerSequence = seq;
        }
        s.model.add({seq, time, kind, id, values["elevator_id"].toString(), details(values), record});
    }
    if (s.model.rows.size() != before || s.report.invalid || s.report.overflow) {
        if (s.model.rows.size() != before && s.follow->isChecked())
            s.view->scrollToBottom();
        s.state->setText(QString("%1 received · %2 missing sequences · %3 device drops · %4 malformed · %5 "
                                 "omitted by PC capacity · %6")
                             .arg(s.model.rows.size())
                             .arg(s.highest - s.seen.size())
                             .arg(s.drops)
                             .arg(s.report.invalid)
                             .arg(s.report.overflow)
                             .arg(s.ending ? "Collecting final datagrams" : "Listening"));
    }
}
void TraceWindow::finish(QString status, std::shared_ptr<const RunResult> result, QJsonArray pcRoundTrips) {
    auto &s = *s_;
    if (s.ending || s.saving || s.done)
        return;
    s.ending = true;
    s.report.status = safeStatus(std::move(status));
    s.report.ended = now();
    s.report.result = std::move(result);
    for (const auto &v : pcRoundTrips)
        s.report.rtts.push_back(only(v.toObject(), {"request_id", "elevator_id", "round_trip_ms"}));
    // The sender may drain for up to 750 ms at close. Allow for LAN delivery.
    s.drain.start(s.socket.state()==QAbstractSocket::BoundState ? 1000 : 0);
}
void TraceWindow::save() {
    auto &s = *s_;
    if (s.saving || s.done)
        return;
    receive(1024);
    if (s.socket.state() == QAbstractSocket::BoundState && s.socket.hasPendingDatagrams())
        ++s.report.overflow;
    s.socket.close();
    s.drain.stop();
    s.saving = true;
    s.report.rows = s.model.rows;
    s.state->setText("Saving run evidence…");
    try {
        s.saveTask = std::async(std::launch::async, writeReport, std::move(s.report));
    } catch (const std::exception &) {
        s.saving = false;
        s.done = true;
        s.poll.stop();
        s.state->setText("Report writer could not start");
        emit reportSaved({});
    }
}
void TraceWindow::completed() {
    auto &s = *s_;
    if (s.done || !s.saveTask.valid())
        return;
    SaveResult result;
    try {
        result = s.saveTask.get();
    } catch (const std::exception &) {
        result.error = "Could not create the run report";
    }
    s.path = result.path;
    s.poll.stop();
    s.done = true;
    s.saving = false;
    s.state->setText(result.error.isEmpty()
                         ? (result.intact ? "Complete device trace · " : "Incomplete evidence · ") + s.path
                         : result.error);
    s.open->setEnabled(!s.path.isEmpty());
    emit reportSaved(s.path);
}
void TraceWindow::finishNow() {
    if (s_->done)
        return;
    if (!s_->ending)
        finish("Interrupted before a terminal PC result");
    // Forced destruction cannot schedule another GUI callback. Use the remainder
    // of the same bounded deadline, including queued datagrams. Normal close is asynchronous.
    QDeadlineTimer limit(qMax(0,s_->drain.remainingTime()));
    while(!s_->saving && s_->socket.state()==QAbstractSocket::BoundState && !limit.hasExpired()){
        receive(1024);
        if(s_->footerReceived())break;
        if(!s_->socket.hasPendingDatagrams() && !s_->socket.waitForReadyRead(int(limit.remainingTime())))break;
    }
    save();
    completed();
}
} // namespace smartelevator
