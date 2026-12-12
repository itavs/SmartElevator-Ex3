#pragma once
#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <memory>

namespace smartelevator {
struct RunResult;
class TraceWindow final : public QDialog {
    Q_OBJECT
  public:
    TraceWindow(QString session, QString bindIPv4, quint16 port, QJsonObject config, QJsonObject scenario,
                QWidget *parent = nullptr, QString reportsRoot = {});
    ~TraceWindow() override;
    quint16 boundPort() const;
    void setConfiguration(QJsonObject config);
    void finish(QString status, std::shared_ptr<const RunResult> result = {}, QJsonArray pcRoundTrips = {});
    void finishNow();
    bool finalized() const;
    QString reportPath() const;
  signals:
    void reportSaved(QString htmlPath);

  private:
    class State;
    std::unique_ptr<State> s_;
    void receive(int budget);
    void save();
    void completed();
};
} // namespace smartelevator
