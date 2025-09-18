#pragma once
#include <QQuickItem>


class ParameterGui : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit ParameterGui(QQuickItem* parent = nullptr);
    ~ParameterGui() override;

    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;

  private:
    double m_position = 0.5;
};
