#include "building_view.hpp"
#include <QGraphicsScene>
#include <QHelpEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QToolTip>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace smartelevator {
namespace {
const QColor background("#111c26"), ink("#eef4f4"), muted("#acbdc7"), grid("#344450");
const QColor accents[]{"#61dbbb","#ffb383","#a7b7ff","#ef93c2","#8bd2f6","#edd381"};
constexpr double gutter=49, topFloor=76, bottomMargin=94;

void label(QPainter& p, QRectF box, const QString& value, QColor color, int size,
           Qt::Alignment align=Qt::AlignCenter, bool bold=false) {
    QFont font=p.font();
    font.setPixelSize(size);
    font.setBold(bold);
    p.setFont(font);
    p.setPen(color);
    const auto text=p.fontMetrics().elidedText(value,Qt::ElideRight,static_cast<int>(box.width()));
    p.drawText(box,align|Qt::AlignVCenter,text);
}

void box(QPainter& p, QRectF rect, QColor fill, QColor border, double radius) {
    p.setPen(border);
    p.setBrush(fill);
    p.drawRoundedRect(rect,radius,radius);
}

double doorOpening(const ElevatorDisplay& car,double time) {
    switch(car.physical.phase){
    case PhysicalPhase::opening:
    case PhysicalPhase::closing: {
        const double duration=car.phase_end_s-car.phase_start_s;
        const double fraction=duration>0?std::clamp((time-car.phase_start_s)/duration,0.0,1.0):1;
        return car.physical.phase==PhysicalPhase::opening?fraction:1-fraction;
    }
    case PhysicalPhase::service_begin:
    case PhysicalPhase::entering:
    case PhysicalPhase::exiting: return 1;
    default: return 0;
    }
}

void cabin(QPainter& p,QPointF center,double cabinWidth,const ElevatorDisplay& car,double time,QColor accent,bool selected) {
    p.save();
    p.translate(center);
    const double side=cabinWidth/2;
    const double door=side-6;
    if(selected){
        p.setPen(QPen(accent,2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(-side-4,-31,cabinWidth+8,62),6,6);
    }
    box(p,{-side,-27,cabinWidth,54},QColor("#233746"),accent,4);
    box(p,{-door,-16,door*2,37},QColor("#0c161c"),QColor("#101a23"),2);
    p.setPen(QPen(accent,2));
    p.drawLine(QPointF(-12,-22),QPointF(12,-22));
    // People inside the doorway represent confirmed onboard passengers only.
    const auto visible=std::min<std::size_t>(car.physical.onboard,4);
    for(std::size_t i=0;i<visible;++i){
        const double x=(static_cast<double>(i)-(visible-1)*0.5)*11;
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawEllipse(QPointF(x,-4),3,3);
        p.drawRoundedRect(QRectF(x-4,1,8,10),2,2);
    }
    const double width=(door-0.8)*(1-doorOpening(car,time));
    if(width>0.2){
        for(double x:{-door,door-width}){
            QLinearGradient steel(x,0,x+width,0);
            steel.setColorAt(0,accent.darker(220));
            steel.setColorAt(1,accent.darker(155));
            p.setBrush(steel);
            p.setPen(Qt::NoPen);
            p.drawRect(QRectF(x,-16,width,37));
            p.setBrush(QColor("#18313d"));
            p.drawRoundedRect(QRectF(x+width*0.32,-11,width*0.36,14),1.5,1.5);
        }
    }
    p.setPen(QPen(accent,2));
    p.drawLine(QPointF(-door,24),QPointF(door,24));
    p.restore();
}

QString stops(const ElevatorDisplay& car) {
    if(!car.remaining_stops)return "No scheduled stops";
    QStringList preview;
    for(std::size_t i=0;i<std::min<std::size_t>(3,car.stop_preview.size());++i)
        preview<<QString::number(car.stop_preview[i]);
    if(car.remaining_stops>3)preview<<"…";
    return QString("%1 stops   %2").arg(car.remaining_stops).arg(preview.join(" › "));
}
}

QString phaseName(PhysicalPhase phase) {
    switch(phase){
    case PhysicalPhase::idle:return "Idle";
    case PhysicalPhase::ready:return "Ready";
    case PhysicalPhase::moving:return "Moving";
    case PhysicalPhase::opening:return "Opening";
    case PhysicalPhase::service_begin:return "Doors open";
    case PhysicalPhase::entering:return "Boarding";
    case PhysicalPhase::exiting:return "Unloading";
    case PhysicalPhase::closing:return "Closing";
    }
    return "Unknown";
}

BuildingView::BuildingView(QWidget* parent):QGraphicsView(parent) {
    setScene(new QGraphicsScene(this));
    setFrameShape(QFrame::NoFrame);
    setRenderHint(QPainter::Antialiasing);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setMinimumHeight(208);
    setToolTip("Drag to pan. Ctrl + wheel to zoom.");
}

void BuildingView::layoutScene(){
    const auto count=frame_?frame_->snapshot->elevators.size():0;
    setSceneRect(0,0,std::max<double>(viewport()->width(),gutter+count*158.0+12),
                 std::max(220,viewport()->height()));
}
void BuildingView::clear(){
    frame_.reset();
    resetTransform();
    layoutScene();
    viewport()->update();
}
void BuildingView::present(const PresentationFrame& frame){
    const bool changedFleet=!frame_||frame_->snapshot->elevators.size()!=frame.snapshot->elevators.size();
    frame_=frame;
    if(changedFleet)layoutScene();
    viewport()->update();
}

void BuildingView::drawBackground(QPainter* painter,const QRectF& exposed){
    auto& p=*painter;
    p.fillRect(exposed,background);
    const auto area=sceneRect();
    if(!frame_ || frame_->snapshot->elevators.empty()){
        p.setPen(QPen(grid,2));
        const auto center=area.center();
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(center.x()-20,center.y()-46,40,38),4,4);
        p.drawLine(center+QPointF(0,-43),center+QPointF(0,-10));
        label(p,area.translated(0,16),"Start a run to view the building",muted,15);
        return;
    }
    const auto& s=*frame_->snapshot;
    const double time=std::clamp(frame_->display_time_s,s.virtual_time_s,
                                 std::max(s.virtual_time_s,s.next_boundary_s.value_or(s.virtual_time_s)));
    const double lastY=area.height()-bottomMargin;
    const double range=std::max(1.0,static_cast<double>(s.max_floor)-static_cast<double>(s.min_floor));
    const auto floorY=[&](double floor){return lastY-(floor-static_cast<double>(s.min_floor))/range*(lastY-topFloor);};
    const double lane=(area.width()-gutter-12)/s.elevators.size();
    label(p,{2,5,gutter-4,28},"FLOOR",muted,10,Qt::AlignCenter,true);
    double previous=lastY+30;
    for(const Floor floor:s.floor_labels){
        const double y=floorY(static_cast<double>(floor));
        if(floor!=s.max_floor && (previous-y<18 || (y-topFloor<18 && floor!=s.min_floor)))continue;
        previous=y;
        p.setPen(grid);
        p.drawLine(QPointF(gutter-6,y),QPointF(area.width()-12,y));
        label(p,{1,y-10,gutter-6,20},QString::number(floor),muted,12);
    }
    for(std::size_t i=0;i<s.elevators.size();++i){
        const auto& car=s.elevators[i];
        const double left=gutter+i*lane, x=left+lane/2;
        if(left>exposed.right()||left+lane<exposed.left())continue;
        const auto accent=accents[i%std::size(accents)];
        const bool selected=s.last_assignment && s.last_assignment->elevator_id==car.id;
        const auto textBox=[&](double y,double h){return QRectF(left+3,y,lane-6,h);};
        label(p,textBox(3,22),QString::fromStdString(car.id),accent,16,Qt::AlignCenter,true);
        QString phase=phaseName(car.physical.phase);
        if(car.motion && car.physical.phase==PhysicalPhase::moving)
            phase=car.motion->to>car.motion->from?"▲  Moving up":"▼  Moving down";
        label(p,textBox(24,17),phase,ink,11);
        const double cabinWidth=std::clamp(lane*0.43,88.0,138.0);
        const double shaft=cabinWidth*0.5+15;
        box(p,{x-shaft,topFloor-32,2*shaft,lastY-topFloor+64},QColor("#0a131c"),grid,4);
        p.setPen(QPen(QColor("#41525f"),1));
        for(double rail:{x-shaft+6,x+shaft-6})
            p.drawLine(QPointF(rail,topFloor-18),QPointF(rail,lastY+18));
        const double yCar=floorY(presentationPosition(car,time));
        p.setPen(QPen(QColor("#586a75"),1));
        for(double cable:{x-3,x+3})
            p.drawLine(QPointF(cable,topFloor-31),QPointF(cable,yCar-27));
        p.setPen(QPen(grid,2));
        for(Floor floor:s.floor_labels){
            const double y=floorY(static_cast<double>(floor));
            p.drawLine(QPointF(x-shaft+2,y),QPointF(x-shaft+9,y));
            p.drawLine(QPointF(x+shaft-9,y),QPointF(x+shaft-2,y));
        }
        if(selected){
            p.setPen(QPen(accent,2));
            p.setBrush(background);
            const double src=floorY(s.last_assignment->pickup),dst=floorY(s.last_assignment->destination);
            p.drawEllipse(QPointF(x-shaft-7,src),4,4);
            const double marker=x+shaft+7;
            p.drawPolygon(QPolygonF{{marker,dst-5},{marker+5,dst},{marker,dst+5},{marker-5,dst}});
        }
        cabin(p,{x,yCar},cabinWidth,car,time,accent,selected);
        label(p,textBox(lastY+31,20),QString("Floor %1   ·   %2 / %3 aboard")
              .arg(car.reported_floor).arg(car.physical.onboard).arg(car.max_persons),ink,12,Qt::AlignCenter,true);
        label(p,textBox(lastY+51,16),QString("%1 / %2 kg%3").arg(car.physical.load_kg,0,'f',1)
              .arg(car.max_weight_kg).arg(car.physical.entry_reserved?"   ·   entry reserved":""),muted,11);
        label(p,textBox(lastY+68,18),stops(car),accent,11);
    }
}
bool BuildingView::viewportEvent(QEvent* event){
    if(event->type()==QEvent::ToolTip && frame_ && !frame_->snapshot->elevators.empty()){
        auto* help=static_cast<QHelpEvent*>(event);
        const auto& s=*frame_->snapshot;
        const double lane=(sceneRect().width()-gutter-12)/s.elevators.size();
        const auto index=static_cast<int>(std::floor((mapToScene(help->pos()).x()-gutter)/lane));
        if(index>=0 && static_cast<std::size_t>(index)<s.elevators.size()){
            const auto& car=s.elevators[index];
            QToolTip::showText(help->globalPos(),QString("%1 · Service floors %2\n%3\nDrag to pan · Ctrl + wheel to zoom")
                .arg(QString::fromStdString(car.id),QString::fromStdString(car.service_floors),stops(car)),viewport());
            return true;
        }
    }
    return QGraphicsView::viewportEvent(event);
}
void BuildingView::resizeEvent(QResizeEvent* event){
    QGraphicsView::resizeEvent(event);
    layoutScene();
}
void BuildingView::wheelEvent(QWheelEvent* event){
    if(event->modifiers()&Qt::ControlModifier){
        const double factor=event->angleDelta().y()>0?1.15:1/1.15;
        const double next=transform().m11()*factor;
        if(next>=0.25&&next<=4)scale(factor,factor);
        event->accept();
    }else QGraphicsView::wheelEvent(event);
}
} // namespace smartelevator
