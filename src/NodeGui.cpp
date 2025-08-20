#include "NodeGui.h"


NodeGui* NodeGui::hoveredNodeGui = nullptr;
QPointF NodeGui::pos = QPointF();

NodeGui::NodeGui(QQuickItem* parent) : QQuickItem(parent)
{
    setFiltersChildMouseEvents(false);
    setAcceptedMouseButtons(Qt::AllButtons);
    setFlag(ItemHasContents, false);
    setAcceptHoverEvents(true);
}

NodeGui::~NodeGui() = default;

void NodeGui::mousePressEvent(QMouseEvent* event)
{
    qDebug() << "!" << (m_node? m_node->name() : "-");
    event->accept();
}

void NodeGui::keyReleaseEvent(QKeyEvent* event)
{
    qDebug() << ": " << event->key()
        << (hoveredNodeGui && hoveredNodeGui->m_node? hoveredNodeGui->m_node->name() : "no node")
        << pos;
}

void NodeGui::hoverEnterEvent(QHoverEvent*)
{
    m_containsMouse = true;
    emit containsMouseChanged();
}

void NodeGui::hoverMoveEvent(QHoverEvent* event)
{
    hoveredNodeGui = this;
    pos = { event->position().x() / width(), event->position().y() / height() };

    event->accept();
}

void NodeGui::hoverLeaveEvent(QHoverEvent*)
{
    m_containsMouse = false;
    emit containsMouseChanged();
}

void NodeGui::setNode(Node* node)
{
    if (node == m_node)
        return;

    m_node = node;
    emit nodeChanged();
}

void NodeGui::setContainsMouse(const bool newValue)
{
    if (newValue == m_containsMouse)
        return;

    m_containsMouse = newValue;
    emit containsMouseChanged();
}

void NodeGui::setPlacementInfo(const QString& newValue)
{
    m_placementInfo = newValue;
}
