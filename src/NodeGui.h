#pragma once
#include <QQuickItem>
#include "Nodes/Node.h"


class NodeGui : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(Node* node READ node WRITE setNode NOTIFY nodeChanged)
    Q_PROPERTY(bool containsMouse READ containsMouse WRITE setContainsMouse NOTIFY containsMouseChanged)
    Q_PROPERTY(QString placementInfo READ placementInfo WRITE setPlacementInfo)

  public:
    enum class GuiType
    {
        Generic,
        Native,
    };
    Q_ENUM(GuiType)

    static NodeGui* hoveredNodeGui;
    static QPointF pos;

    explicit NodeGui(QQuickItem* parent = nullptr);
    ~NodeGui() override;

    void keyReleaseEvent(QKeyEvent* event) override;

    void hoverEnterEvent(QHoverEvent*) override;
    void hoverMoveEvent(QHoverEvent* event) override;
    void hoverLeaveEvent(QHoverEvent*) override;


    [[nodiscard]] Node* node() const { return m_node; }
    void setNode(Node* node);

    [[nodiscard]] bool containsMouse() const { return m_containsMouse; }
    void setContainsMouse(bool newValue);

    [[nodiscard]] const QString& placementInfo() const { return m_placementInfo; }
    void setPlacementInfo(const QString& newValue);


  signals:
    void nodeChanged();
    void containsMouseChanged();


  protected:
    Node* m_node = nullptr;
    bool m_containsMouse = false;
    QString m_placementInfo;

};
