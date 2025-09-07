#include "AudioEngine.h"
#include <QAction>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickView>
#include <QTimer>
#include <QUndoStack>
#include <rtaudio/RtAudio.h>
#include <rtmidi/RtMidi.h>
#include "Nodes/ChannelStrip.h"
#include "Nodes/PluginHost.h"


AudioEngine* inst_ = nullptr;
enum class ThreadType
{
    Unknown,
    MainThread,
    AudioThread,
};
thread_local auto threadType = ThreadType::Unknown;

AudioEngine* AudioEngine::instance()
{
    return inst_;
}

AudioEngine::AudioEngine(QObject* parent) : QObject{parent}, BaseHost("Clap Workbench", "witte", "io.github.witte", "0.0.1")
{
    inst_ = this;
    threadType = ThreadType::MainThread;

    m_rootNode = dynamic_cast<ChannelStrip*>(Node::create(nullptr, { {"type", "ChannelStrip"}}));

    connect(this, &AudioEngine::readyToDeactivate, this, &AudioEngine::deactivate);

    m_undoStack = new QUndoStack(this);
}

AudioEngine::~AudioEngine()
{
    deactivate();
    m_rootNode->deleteLater();
}

PluginManager* AudioEngine::pluginManager() const
{
    return PluginManager::instance();
}

void AudioEngine::activate()
{
    m_audio = std::make_unique<RtAudio>();
    if (!m_audio)
    {
        std::cout << "no audio :(" << std::endl;
        auto curStatus = m_status.load();
        curStatus.status = S::Inactive;
        m_status.store(curStatus);
        emit isActivatedChanged();

        return;
    }

    m_midiIn = std::make_unique<RtMidiIn>();
    for (unsigned int i = 0; i < m_midiIn->getPortCount(); ++i)
    {
        std::string portName = m_midiIn->getPortName(i);
        std::cout << "  Input Port #" << i << ": " << portName << '\n';

        if (i > 0)
            m_midiIn->openPort(i);
    }

    RtAudio::StreamParameters inParams;
    inParams.deviceId = m_audio->getDefaultInputDevice();

    const auto inputDeviceInfo = m_audio->getDeviceInfo(inParams.deviceId);
    m_inputChannelCount = static_cast<int>(inputDeviceInfo.inputChannels);
    if (m_inputChannelCount > 2)
        m_inputChannelCount = 2;

    inParams.firstChannel = 0;
    inParams.nChannels = m_inputChannelCount;

    RtAudio::StreamParameters outParams;
    outParams.deviceId = m_audio->getDefaultOutputDevice();

    const auto outputDeviceInfo = m_audio->getDeviceInfo(outParams.deviceId);
    m_outputChannelCount = static_cast<int>(outputDeviceInfo.outputChannels);
    if (m_outputChannelCount > 2)
        m_outputChannelCount = 2;

    outParams.firstChannel = 0;
    outParams.nChannels = m_outputChannelCount;

    m_audio->openStream(&outParams,
                       &inParams,
                       RTAUDIO_FLOAT32,
                       m_sampleRate,
                       &m_bufferSize,
                       &AudioEngine::audioCallback,
                       this);

    m_rootNode->setPorts(2, nullptr, 2, nullptr);
    m_rootNode->activate(m_sampleRate, static_cast<int>(m_bufferSize));

    auto curStatus = m_status.load();
    curStatus.status = S::Stopped;
    m_status.store(curStatus);
    emit isActivatedChanged();

    m_audio->startStream();
}

void AudioEngine::requestDeactivate()
{
    if (!m_audio)
        return;

    auto curStatus = m_status.load();
    curStatus.status = S::DeactivateRequested;
    m_status.store(curStatus);
}

void AudioEngine::deactivate()
{
    qDebug() << "AudioEngine::deactivate";

    auto curStatus = m_status.load();
    curStatus.status = S::Inactive;
    m_status.store(curStatus);
    emit isActivatedChanged();
    emit isPlayingChanged();

    if (m_audio && m_audio->isStreamOpen())
    {
        m_audio->stopStream();
        m_audio->closeStream();
    }

    m_rootNode->deactivate();

    m_audio.reset();
}

void AudioEngine::pause()
{
    auto curStatus = m_status.load();
    if (curStatus.status <= S::Stopped)
        return;

    curStatus.status = S::Stopped;
    m_status.store(curStatus);
    m_isPlaying = false;
    emit isPlayingChanged();
}

void AudioEngine::stop()
{
    setIsPlaying(false);
    currentSample = 0;
    songPosBeats = 0.0;
}

void AudioEngine::loadSession(const QString& path)
{
    if (path.isEmpty())
        return;

    QFile file(path.startsWith("file://")? path.mid(7) : path);
    if (!file.open(QIODevice::ReadOnly))
    {
        qWarning() << "Failed to open file for reading:" << path;
        return;
    }

    auto oldStatus = m_status.load();
    if (oldStatus.status >= S::Stopped)
        oldStatus.status = S::Stopped;
    m_status.store(oldStatus);

    const auto jsonData = file.readAll();
    const auto jsonDoc = QJsonDocument::fromJson(jsonData);

    m_rootNode = dynamic_cast<ChannelStrip*>(Node::create(nullptr, jsonDoc.object()));

    if (!m_rootNode)
    {
        qWarning() << "could not load session:" << path;
        return;
    }

    if (oldStatus.status >= S::Stopped)
    {
        m_rootNode->setPorts(2, nullptr, 2, nullptr);
        m_rootNode->activate(m_sampleRate, static_cast<int>(m_bufferSize));
    }

    emit rootNodeChanged();
    emit m_rootNode->channelsChanged();
}

void AudioEngine::addNewChannelStrip()
{
    auto oldStatus = m_status.load();
    const auto curStatusStatus = oldStatus.status;
    oldStatus.status = S::Stopped;
    m_status.store(oldStatus);

    QJsonObject pluginStateJson;
    pluginStateJson["type"] = "ChannelStrip";

    auto* newChannelStrip = Node::create(m_rootNode, pluginStateJson);
    m_rootNode->m_channels.append(newChannelStrip);

    oldStatus.status = curStatusStatus;
    m_status.store(oldStatus);
    emit rootNodeChanged();
}

void AudioEngine::unload(Node* pluginToUnload)
{
    if (!pluginToUnload)
        return;

    auto* parent = dynamic_cast<Node*>(pluginToUnload->parent());
    if (!parent)
        return;

    ++parent->pendingTopologyChanges;

    QTimer::singleShot(700, this, [parent, pluginToUnload]()
    {
        parent->m_nodes.removeAll(pluginToUnload);
        emit parent->nodesChanged();

        --parent->pendingTopologyChanges;
        pluginToUnload->deleteLater();
    });
}

bool AudioEngine::isActivated() const
{
    return m_status.load().status >= S::Stopped;
}

void AudioEngine::setIsActivated(const bool newIsActivated)
{
    const auto curStatus = m_status.load();

    if (newIsActivated)
    {
        if (curStatus.status >= S::Stopped)
            return;

        activate();
        return;
    }

    if (curStatus.status <= S::OnError)
        return;

    requestDeactivate();
}

bool AudioEngine::isPlaying() const
{
    // return m_status.load().status >= S::Starting && m_status.load().status <= S::Running;
    return m_isPlaying;
}

void AudioEngine::setIsPlaying(const bool newIsPlaying)
{
    auto status = m_status.load();
    if (newIsPlaying == m_isPlaying)
        return;

    if (newIsPlaying)
        status.status = S::Starting;
    else
        status.status = S::StopRequested;

    m_isPlaying = newIsPlaying;

    m_status.store(status);
    emit isPlayingChanged();
}

double AudioEngine::bpm() const { return m_bpm; }

void AudioEngine::setBpm(const double newBpm)
{
    if (qFuzzyCompare(newBpm, m_bpm))
        return;

    m_bpm = newBpm;

    emit bpmChanged();
}

bool AudioEngine::threadCheckIsMainThread() const noexcept
{
    return threadType == ThreadType::MainThread;
}

bool AudioEngine::threadCheckIsAudioThread() const noexcept
{
    return threadType != ThreadType::MainThread;
}

void AudioEngine::undo() const { m_undoStack->undo(); }

int AudioEngine::audioCallback(void* outputBuffer, void*, const unsigned int frameCount,
                               const double currentTime, RtAudioStreamStatus,
                               void* data)
{
    auto* engine = static_cast<AudioEngine*>(data);
    auto status = engine->m_status.load();

    auto* out = static_cast<float*>(outputBuffer);

    if (status.status == S::Stopped || status.isBypassed)
    {
        for (unsigned int i = 0; i < frameCount; ++i)
        {
            out[2 * i]     = 0.0f;
            out[2 * i + 1] = 0.0f;
        }

        return 0;
    }

    if (status.status == S::DeactivateRequested)
    {
        status.status = S::Stopped;
        engine->m_status.store(status);
        emit engine->readyToDeactivate();

        for (unsigned int i = 0; i < frameCount; ++i)
        {
            out[2 * i]     = 0.0f;
            out[2 * i + 1] = 0.0f;
        }

        return 0;
    }

    if (status.status == S::StopRequested)
    {
        engine->m_rootNode->processNoteRawMidi(0, {0x00, 0x00, 0x00});

        status.status = S::Stopping;
        engine->m_status.store(status);
    }

    const auto samplesPerBeat = engine->m_sampleRate * (60.0 / engine->m_bpm);
    engine->beatsPerBuffer = engine->m_bufferSize / samplesPerBeat;

    if (status.status == S::Starting)
    {
        for (unsigned int i = 0; i < frameCount; ++i)
        {
            out[2 * i]     = 0.0f;
            out[2 * i + 1] = 0.0f;
        }

        engine->m_rootNode->startProcessing();

        status.status = S::Running;
        engine->m_status.store(status);
    }

    // Midi
    {
        auto& midiBuffer = engine->m_midiInBuffer;
        while (engine->m_midiIn && engine->m_midiIn->isPortOpen())
        {
            const auto msgTime = engine->m_midiIn->getMessage(&midiBuffer);
            if (midiBuffer.empty())
                break;

            const double deltaMs = currentTime - msgTime;
            double deltaSample = (deltaMs * engine->m_sampleRate) / 1000;

            if (deltaSample >= frameCount)
                deltaSample = frameCount - 1;

            const int32_t sampleOffset = static_cast<int>(frameCount) - static_cast<int>(deltaSample);

            engine->m_rootNode->processNoteRawMidi(sampleOffset, midiBuffer);
        }
    }

    auto& m_process = engine->m_process;

    clap_event_transport transport_event = {};
    transport_event.header.size = sizeof(clap_event_transport);
    transport_event.header.time = 0;
    transport_event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    transport_event.header.type = CLAP_EVENT_TRANSPORT;
    transport_event.header.flags = 0;

    transport_event.flags = CLAP_TRANSPORT_HAS_TEMPO |
                            CLAP_TRANSPORT_HAS_BEATS_TIMELINE;

    if (engine->isPlaying())
        transport_event.flags |= CLAP_TRANSPORT_IS_PLAYING;

    m_process.frames_count = engine->m_bufferSize;

    transport_event.song_pos_beats =
        static_cast<clap_beattime>(std::round(CLAP_BEATTIME_FACTOR * engine->songPosBeats));
    transport_event.song_pos_seconds = engine->currentSample / static_cast<int64_t>(engine->m_sampleRate);

    transport_event.tempo = engine->m_bpm;
    transport_event.tempo_inc = 0.0;

    m_process.transport = &transport_event;

    // m_process.in_events = m_evIn.clapInputEvents();
    // m_process.out_events = m_evOut.clapOutputEvents();

    // m_process.audio_inputs = &m_audioIn;
    m_process.audio_inputs_count = 1;
    // m_process.audio_outputs = &m_audioOut;
    m_process.audio_outputs_count = 1;


    engine->m_rootNode->process(engine->m_process);

    bool isSilent = true;
    for (unsigned int i = 0; i < frameCount; ++i)
    {
        static int warnVolumeError = 1;
        --warnVolumeError;

        if (engine->m_rootNode->buffer[0][i] > 1.0f || engine->m_rootNode->buffer[1][i] > 1.0f)
        {
            if (warnVolumeError <= 0)
            {
                qWarning() << "trash at " << i
                    << ": " << engine->m_rootNode->buffer[0][i]
                    << ", " << engine->m_rootNode->buffer[1][i];
                warnVolumeError = 24000;
            }

            std::memset(engine->m_rootNode->buffer[0], 0, frameCount * sizeof(float));
            std::memset(engine->m_rootNode->buffer[1], 0, frameCount * sizeof(float));
            std::memset(out, 0, frameCount * sizeof(float) * 2);

            engine->m_rootNode->setIsByPassed(true);

            break;
        }

        const float l = engine->m_rootNode->buffer[0][i];
        const float r = engine->m_rootNode->buffer[1][i];

        if (l > 0.01f || r > 0.01f)
            isSilent = false;

        out[2 * i]     = l;
        out[2 * i + 1] = r;
    }

    if (isSilent && status.status != S::Running)
    {
        status.status = S::Stopped;
        engine->m_status.store(status);
        engine->m_rootNode->stopProcessing();
    }

    if (status.status == S::Running)
        engine->songPosBeats += engine->beatsPerBuffer;

    return 0;
}

bool AudioEngine::guiRequestResize(uint32_t, uint32_t) noexcept
{
    return false;
    // return Host<clap::helpers::MisbehaviourHandler::Terminate, clap::helpers::CheckingLevel::Maximal>::guiRequestResize(
    //     width, height);
}
void AudioEngine::logLog(clap_log_severity severity, const char* message) const noexcept
{
    qDebug() << severity << ":" << message;
}
