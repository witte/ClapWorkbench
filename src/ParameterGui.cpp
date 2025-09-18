#include "ParameterGui.h"
#include <QSGSimpleRectNode>


ParameterGui::ParameterGui(QQuickItem* parent) : QQuickItem{parent}
{
    setFlag(ItemHasContents, true);
}

ParameterGui::~ParameterGui() = default;

QSGNode* ParameterGui::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
{
    QSGSimpleRectNode* node = static_cast<QSGSimpleRectNode*>(oldNode);
    if (!node)
        node = new QSGSimpleRectNode();

    const QRectF rect(width() * m_position, 0, 10, 30); // your handle's size
    node->setRect(rect);
    node->setColor(Qt::blue);

    return node;
}