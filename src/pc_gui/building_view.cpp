#include "building_view.hpp"
#include <QGraphicsScene>
#include <QPainter>
#include <cmath>
#include <QFontMetrics>

namespace smartelevator {
QString phaseName(PhysicalPhase p){switch(p){case PhysicalPhase::idle:return "Idle / closed";case PhysicalPhase::ready:return "Ready";case PhysicalPhase::moving:return "Moving";case PhysicalPhase::opening:return "Opening doors";case PhysicalPhase::service_begin:return "Doors open";case PhysicalPhase::entering:return "Boarding";case PhysicalPhase::exiting:return "Alighting";case PhysicalPhase::closing:return "Closing doors";}return "Unknown";}
BuildingView::BuildingView(QWidget* parent):QGraphicsView(parent),scene_(new QGraphicsScene(this)){setScene(scene_);setRenderHint(QPainter::Antialiasing);setBackgroundBrush(QColor("#0c1524"));setFrameShape(QFrame::NoFrame);setDragMode(QGraphicsView::ScrollHandDrag);setTransformationAnchor(QGraphicsView::AnchorUnderMouse);}
double BuildingView::floorY(double floor) const {return 80+(static_cast<double>(max_)-floor)/std::max(1.0,static_cast<double>(max_)-static_cast<double>(min_))*(height_-175);}
void BuildingView::clear(){scene_->clear();cars_.clear();clock_=nullptr;last_.reset();}
void BuildingView::build(const GuiSnapshot& s){
    clear();min_=s.min_floor;max_=s.max_floor;height_=std::max(240.0,static_cast<double>(viewport()->height()-4));const double width=std::max(static_cast<double>(viewport()->width()-4),110+170.0*s.elevators.size());scene_->setSceneRect(0,0,width,height_);
    auto text=[&](QString value,double x,double y,QColor color){auto* item=scene_->addSimpleText(value);item->setFont(QFont("Segoe UI",9));item->setBrush(color);item->setPos(x,y);return item;};
    text(QString::fromStdString(s.building_name),20,12,QColor("#e2e8f0"));clock_=text("",20,38,QColor("#91a7c3"));
    const auto allowed=static_cast<std::size_t>(std::max(1,int((height_-175)/18)));
    const auto stride=std::max<std::size_t>(1,(s.floor_labels.size()+allowed-1)/allowed);
    for(std::size_t n=0;n<s.floor_labels.size();++n){if(n%stride&&n+1!=s.floor_labels.size())continue;const Floor f=s.floor_labels[n];const double y=floorY(static_cast<double>(f));scene_->addLine(55,y,width-15,y,QPen(QColor("#24354c")));text(QString::number(f),15,y-10,QColor("#91a7c3"));}
    const QColor colors[]={QColor("#38bdf8"),QColor("#2dd4bf"),QColor("#c084fc"),QColor("#fbbf24")};
    for(std::size_t i=0;i<s.elevators.size();++i){
        const auto& car=s.elevators[i];const double x=110+170.0*i;
        scene_->addRect(x-46,62,92,height_-139,QPen(QColor("#334963")),QBrush(QColor("#101e31")));
        text(QString::fromStdString(car.id),x-40,48,colors[i%4]);
        auto* body=scene_->addRect(0,0,86,36,QPen(colors[i%4],2),QBrush(colors[i%4]));body->setZValue(2);
        auto* left=new QGraphicsRectItem(body);auto* right=new QGraphicsRectItem(body);left->setBrush(QColor("#16304a"));right->setBrush(QColor("#16304a"));
        auto* occupancy=new QGraphicsSimpleTextItem(body);occupancy->setBrush(Qt::white);occupancy->setPos(16,9);occupancy->setZValue(3);
        auto* status=text("",x-52,height_-73,QColor("#cbd5e1"));auto* served=text(QFontMetrics(QFont("Segoe UI",9)).elidedText("Serves: "+QString::fromStdString(car.service_floors),Qt::ElideRight,155),x-52,height_-20,QColor("#7c93af"));served->setToolTip(QString::fromStdString(car.service_floors));
        cars_.push_back({body,left,right,occupancy,status});
    }
    fit();
}
void BuildingView::present(const PresentationFrame& frame){
    const auto& s=*frame.snapshot;if(cars_.size()!=s.elevators.size()||min_!=s.min_floor||max_!=s.max_floor)build(s);
    last_=frame;
    const double time=std::max(s.virtual_time_s,std::min(frame.display_time_s,s.next_boundary_s.value_or(s.virtual_time_s)));
    clock_->setText(QString("Committed %1 s   |   presentation %2 s").arg(s.virtual_time_s,0,'f',3).arg(time,0,'f',3));
    for(std::size_t i=0;i<cars_.size();++i){
        const auto& car=s.elevators[i];auto& items=cars_[i];const double x=110+170.0*i;
        items.body->setPos(x-43,floorY(presentationPosition(car,time))-18);
        const auto phase=car.physical.phase;double open=phase==PhysicalPhase::service_begin||phase==PhysicalPhase::entering||phase==PhysicalPhase::exiting?1:0;
        if(phase==PhysicalPhase::opening||phase==PhysicalPhase::closing){const double duration=car.phase_end_s-car.phase_start_s;double fraction=duration>0?(time-car.phase_start_s)/duration:1;fraction=std::clamp(fraction,0.0,1.0);open=phase==PhysicalPhase::opening?fraction:1-fraction;}
        const double panel=35*(1-open)+3;items.left->setRect(4,4,panel,28);items.right->setRect(82-panel,4,panel,28);
        items.occupancy->setText(QString("%1 / %2").arg(car.physical.onboard).arg(car.max_persons));
        QString queue;for(std::size_t j=0;j<std::min<std::size_t>(5,car.stop_preview.size());++j){if(j)queue+=" > ";queue+=QString::number(car.stop_preview[j]);}if(car.remaining_stops>5)queue+=" ...";
        items.status->setText(phaseName(phase)+QString(" · f%1\n%2 / %3 kg%4\n%5 stops: %6").arg(car.reported_floor).arg(car.physical.load_kg,0,'f',1).arg(car.max_weight_kg,0,'f',0).arg(car.physical.entry_reserved?" + entry":"").arg(car.remaining_stops).arg(queue));
    }
}
void BuildingView::fit(){resetTransform();}
void BuildingView::resizeEvent(QResizeEvent* e){QGraphicsView::resizeEvent(e);if(last_){const auto frame=*last_;build(*frame.snapshot);present(frame);}}
void BuildingView::wheelEvent(QWheelEvent* e){if(e->modifiers()&Qt::ControlModifier){const double factor=e->angleDelta().y()>0?1.15:1/1.15;const double next=transform().m11()*factor;if(next>=0.1&&next<=4)scale(factor,factor);e->accept();}else QGraphicsView::wheelEvent(e);}
} // namespace smartelevator
