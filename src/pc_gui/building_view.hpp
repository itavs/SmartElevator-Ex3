#pragma once
#include "smartelevator/presentation_mailbox.hpp"
#include <QGraphicsView>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>
#include <QResizeEvent>
#include <QWheelEvent>

namespace smartelevator {
QString phaseName(PhysicalPhase);
class BuildingView final:public QGraphicsView {
public:
    explicit BuildingView(QWidget* parent=nullptr);
    void present(const PresentationFrame&);
    void clear();
protected:
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
private:
    struct CarItems {QGraphicsRectItem *body,*left,*right;QGraphicsSimpleTextItem *occupancy,*status;};
    void build(const GuiSnapshot&);
    void fit();
    QGraphicsScene* scene_;
    QGraphicsSimpleTextItem* clock_=nullptr;
    std::vector<CarItems> cars_;
    Floor min_=0,max_=1;
    double height_=400;
    std::optional<PresentationFrame> last_;
    double floorY(double floor) const;
};
} // namespace smartelevator
