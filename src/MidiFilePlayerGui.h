#pragma once
#include "NodeGui.h"


class MidiFilePlayerGui : public NodeGui
{
    Q_OBJECT

  public:
    explicit MidiFilePlayerGui(QQuickItem* parent = nullptr);
    ~MidiFilePlayerGui() override;

    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override;
};
