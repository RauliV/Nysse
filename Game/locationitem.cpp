#include "locationitem.hh"


LocationItem::LocationItem(QObject *parent, int x, int y, int type, std::shared_ptr<QImage> icon, std::shared_ptr<Interface::IStop> place) : QObject(parent), x_(x), y_(y), type_(type), icon_(icon), place_(place)
{
    setPos(mapToParent(x_, y_));
    this->setEnabled(true);
}

QRectF LocationItem::boundingRect() const
{
    return QRectF(0, 0, WIDTH, HEIGHT);
}

void LocationItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    QRectF bounds = boundingRect();
    if (place_ != nullptr && toolTip().isEmpty())
    {
        setToolTip(place_->getName());
    }
    if(icon_== nullptr)
    {
        // Pankkiautomaatti (ei kuvaketta): vihreä laatta ja €-merkki
        painter->setBrush(QColor(20, 140, 60));
        painter->setPen(Qt::white);
        painter->drawRoundedRect(bounds, 3, 3);
        QFont font = painter->font();
        font.setBold(true);
        font.setPixelSize(static_cast<int>(bounds.height() * 0.8));
        painter->setFont(font);
        painter->drawText(bounds, Qt::AlignCenter, QString::fromUtf8("€"));
    }
    else
    {
        painter->drawImage(bounds, *icon_);
    }
}

void LocationItem::setCoord(int x, int y)
{
    setX( x );
    setY( y );
}

void LocationItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
        QGraphicsItem::mousePressEvent(event);
        emit itemClicked(place_);
}
