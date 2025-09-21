#include "ChannelStrip.h"
#include <QTimer>
#include <QJsonArray>
#include "PluginManager.h"


ChannelStrip::ChannelStrip(Node* parent) : Node(parent, Type::ChannelStrip)
{
    buffer[0] = static_cast<float*>(std::calloc(1, m_bufferSize * 4));
    buffer[1] = static_cast<float*>(std::calloc(1, m_bufferSize * 4));
}

ChannelStrip::~ChannelStrip()
{
    free(buffer[0]);
    free(buffer[1]);

    buffer[0] = nullptr;
    buffer[1] = nullptr;
}

void ChannelStrip::setPorts(const int numInputs, float**, const int numOutputs, float**)
{
    for (auto* node : m_nodes)
        node->setPorts(numInputs, buffer, numOutputs, buffer);

    for (auto* node : m_channels)
        node->setPorts(numInputs, buffer, numOutputs, buffer);
}

void ChannelStrip::activate(const std::int32_t sampleRate, const std::int32_t blockSize)
{
    m_bufferSize = blockSize;

    std::memset(buffer[0], 0, m_bufferSize * sizeof(float));
    std::memset(buffer[1], 0, m_bufferSize * sizeof(float));

    for (auto* node : m_nodes)
        node->activate(sampleRate, blockSize);

    for (auto* node : m_channels)
        node->activate(sampleRate, blockSize);

    auto curStatus = status.load();
    curStatus.status = S::Stopped;
    status.store(curStatus);
}

void ChannelStrip::deactivate()
{
    for (auto* node: m_nodes)
        node->deactivate();

    for (auto* node: m_channels)
        node->deactivate();
}

void ChannelStrip::startProcessing()
{
    Node::startProcessing();

    for (auto* plugin : m_channels)
    {
        plugin->startProcessing();
    }

    auto curStatus = status.load();
    curStatus.status = S::Running;
    status.store(curStatus);
}

void ChannelStrip::stopProcessing()
{
    Node::stopProcessing();

    for (auto* plugin : m_channels)
        plugin->stopProcessing();

    auto curStatus = status.load();
    curStatus.status = S::Stopped;
    status.store(curStatus);
}

void ChannelStrip::processNoteRawMidi(const int sampleOffset, const std::vector<unsigned char>& data)
{
    for (auto* plugin : m_nodes)
        plugin->processNoteRawMidi(sampleOffset, data);

    for (auto* plugin : m_channels)
        plugin->processNoteRawMidi(sampleOffset, data);
}

void ChannelStrip::process(const clap_process& process)
{
    std::memset(buffer[0], 0, m_bufferSize * sizeof(float));
    std::memset(buffer[1], 0, m_bufferSize * sizeof(float));

    const auto curStatus = status.load();
    if (pendingTopologyChanges > 0)
        return;

    if (curStatus.status == S::Starting)
    {
        startProcessing();
    }
    else if (curStatus.status != S::Running)
    {
        return;
    }

    for (auto* node : m_channels)
    {
        node->process(process);

        for (unsigned int i = 0; i < m_bufferSize; ++i)
        {
            buffer[0][i] += node->buffer[0][i];
            buffer[1][i] += node->buffer[1][i];
        }
    }

    const clap::helpers::EventList* lastPluginEventsOut = nullptr;
    for (auto* plugin : m_nodes)
    {
        if (lastPluginEventsOut)
        {
            for (uint32_t i = 0; i < lastPluginEventsOut->size(); ++i)
            {
                const clap_event_header_t* ev = lastPluginEventsOut->get(i);
                if (!ev || ev->type == CLAP_EVENT_PARAM_VALUE || ev->type == CLAP_EVENT_PARAM_MOD)
                    continue;

                plugin->m_evIn.tryPush(ev);
            }
        }

        plugin->process(process);

        if (plugin->m_process.out_events)
            lastPluginEventsOut = static_cast<clap::helpers::EventList*>(plugin->m_process.out_events->ctx);
        else
            lastPluginEventsOut = nullptr;
    }

    if (curStatus.isBypassed)
    {
        std::memset(buffer[0], 0, m_bufferSize * sizeof(float));
        std::memset(buffer[1], 0, m_bufferSize * sizeof(float));

        return;
    }

    const auto outputVolume = m_outputVolume.load();

    for (unsigned int i = 0; i < m_bufferSize; ++i)
    {
        buffer[0][i] *= outputVolume;
        buffer[1][i] *= outputVolume;
    }
}

QJsonObject ChannelStrip::getState() const
{
    QJsonObject state;
    state["type"] = "ChannelStrip";
    state["name"] = m_name;
    state["isBypassed"] = status.load().isBypassed;
    state["outputVolume"] = m_outputVolume.load();

    QJsonArray channelsArray;
    for (const auto* node : m_channels)
        channelsArray.append(node->getState());

    state["channels"] = channelsArray;

    QJsonArray jsonArray;
    for (const auto* node : m_nodes)
        jsonArray.append(node->getState());

    state["nodes"] = jsonArray;
    return state;
}

void ChannelStrip::loadState(const QJsonObject& stateToLoad)
{
    if (stateToLoad.isEmpty())
        return;

    Status status_;
    status_.isBypassed = stateToLoad["isBypassed"].toBool();
    status.store(status_);
    setOutputVolume(stateToLoad["outputVolume"].toDouble());
    setName(stateToLoad["name"].toString());

    for (const auto plugins = stateToLoad["channels"].toArray(); const auto& jsPluginRef : plugins)
    {
        const auto jsPlugin = jsPluginRef.toObject();
        auto* plugin = Node::create(this, jsPlugin);
        m_channels.push_back(plugin);
    }

    for (const auto plugins = stateToLoad["nodes"].toArray(); const auto& jsPluginRef : plugins)
    {
        const auto jsPlugin = jsPluginRef.toObject();
        auto* plugin = Node::create(this, jsPlugin);
        m_nodes.push_back(plugin);
    }

    emit channelsChanged();
    emit nodesChanged();
}

float ChannelStrip::outputVolume() const
{
    return m_outputVolume.load();
}

void ChannelStrip::setOutputVolume(const float newOutputVolume)
{
    if (qFuzzyCompare(newOutputVolume, m_outputVolume))
        return;

    m_outputVolume = newOutputVolume;

    emit outputVolumeChanged();
}

void ChannelStrip::addNode(const QJsonObject& /*state*/)
{
    ++pendingTopologyChanges;

    QTimer::singleShot(700, this, [this]()
    {
        auto* plugin = Node::create(this, {{"type", "ChannelStrip"}});
        plugin->setPorts(2, nullptr, 2, nullptr);
        plugin->activate(48000, m_bufferSize);

        auto tmpStatus = status.load();
        tmpStatus.status = S::Starting;
        plugin->status.store(tmpStatus);

        m_channels.push_back(plugin);
        emit channelsChanged();

        --pendingTopologyChanges;
    });
}

void ChannelStrip::removeNode(Node* nodeToRemove, const QString&)
{
    if (!nodeToRemove)
        return;

    if (const auto* parent = nodeToRemove->parent(); !parent || parent != this)
        return;

    ++pendingTopologyChanges;

    QTimer::singleShot(700, this, [this, nodeToRemove]()
    {
        if (nodeToRemove->type() == Node::Type::ChannelStrip)
        {
            m_channels.removeAll(nodeToRemove);
            emit channelsChanged();
        }
        else
        {
            m_nodes.removeAll(nodeToRemove);
            emit nodesChanged();
        }

        if (nodeToRemove)
            nodeToRemove->deleteLater();

        --pendingTopologyChanges;
    });
}

void ChannelStrip::load(Node* plugin, const QString& path, const int pluginIndex)
{
    if (plugin)
        plugin->setIsByPassed(true);

    Node* nodeToReload = plugin;

    if (path.startsWith(":/"))
    {
        if (nodeToReload == nullptr)
        {
            nodeToReload = Node::create(nullptr, { {"type", "MidiFilePlayer"}});
            m_nodes.push_back(nodeToReload);
        }
    }
    else
    {
        int index = m_nodes.indexOf(plugin);

        auto* newPlugin = dynamic_cast<PluginHost*>(Node::create(this, {
            { "type", "PluginHost" },
            { "path", path },
            { "index", pluginIndex},
            { "stateData", "" },
            { "isBypassed", false }
        }));

        if (plugin == nullptr)
        {
            m_nodes.push_back(newPlugin);
        }
        else
        {
            m_nodes[index] = newPlugin;
            delete plugin;
        }


        if (status.load().status >= S::Stopped)
        {
            newPlugin->setPorts(2, buffer, 2, buffer);
            newPlugin->activate(48000, static_cast<int>(m_bufferSize));

            auto tmpStatus = status.load();
            tmpStatus.status = S::Starting;
            newPlugin->status.store(tmpStatus);
        }

        emit newPlugin->nameChanged();
        // emit plugin->hasNativeGUIChanged();
    }

    emit nodesChanged();
}

void ChannelStrip::reorder(const int from, const int to)
{
    const auto oldStatus = status.load();
    auto tmpStatus = oldStatus;
    tmpStatus.status = S::Inactive;

    status.store(tmpStatus);

    const auto element = m_nodes.takeAt(from);
    m_nodes.insert(to, element);

    status.store(oldStatus);

    emit nodesChanged();
}
