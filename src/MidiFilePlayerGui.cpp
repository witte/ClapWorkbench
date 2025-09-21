#include "MidiFilePlayerGui.h"
#include "AudioEngine.h"
#include "MidiFilePlayer.h"
#include <QSGSimpleRectNode>


class LiveParameterUpdater
{
  public:
    static LiveParameterUpdater& inst()
    {
        static LiveParameterUpdater _inst;
        return _inst;
    }

    LiveParameterUpdater()
    {
        QObject::connect(AudioEngine::instance(), &AudioEngine::isPlayingChanged,  [this]()
        {
            qDebug() << "LiveParameterUpdater()";

            if (AudioEngine::instance()->isPlaying())
            {
                liveUpdateGuis = true;
                startUpdating();
            }
            else
            {
                liveUpdateGuis = false;
            }
        });
    }

    void add(MidiFilePlayerGui* gui)
    {
        list.emplace_back(gui);
    }

    void remove(MidiFilePlayerGui* gui)
    {
        const auto index = list.indexOf(gui);
        list.remove(index);
    }

    void startUpdating()
    {
        liveUpdateGuis = true;

        for (auto* gui : list)
            gui->update();
    }

    bool liveUpdateGuis = false;
    QList<MidiFilePlayerGui*> list;
};


MidiFilePlayerGui::MidiFilePlayerGui(QQuickItem* parent) : NodeGui{parent}
{
    setFlag(ItemHasContents, true);
    LiveParameterUpdater::inst().add(this);
}

MidiFilePlayerGui::~MidiFilePlayerGui()
{
    LiveParameterUpdater::inst().remove(this);
}

QSGNode* MidiFilePlayerGui::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*)
{
    if (!LiveParameterUpdater::inst().liveUpdateGuis || !m_node)
        return oldNode;

    const auto* player = dynamic_cast<MidiFilePlayer*>(m_node);
    if (!player)
    {
        qWarning() << "MidiFilePlayerGui: node is not a MidiFilePlayer!" << m_node->name();
        return oldNode;
    }

    auto* rectNode = dynamic_cast<QSGSimpleRectNode*>(oldNode);
    if (!rectNode)
        rectNode = new QSGSimpleRectNode();

    const QRectF rect(1, 1,
        (width() - 2) * (player->m_playHeadPositionInBeats / player->m_lengthInBeats), height() - 1);
    rectNode->setRect(rect);
    rectNode->setColor(Qt::darkBlue);

    update();

    return rectNode;
}
