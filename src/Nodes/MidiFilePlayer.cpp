#include "MidiFilePlayer.h"
#include "AudioEngine.h"
extern "C"
{
#include "MidiFilePlayer/midifile.h"
}

MidiFilePlayer::MidiFilePlayer(Node* parent) : Node(parent, Type::MidiFilePlayer) {}

MidiFilePlayer::~MidiFilePlayer() = default;

void MidiFilePlayer::setPorts(const int numInputs, float** inputs, const int numOutputs, float** outputs)
{
    m_audioIn.channel_count = numInputs;
    m_audioIn.data32 = inputs;
    m_audioIn.constant_mask = 0;
    m_audioIn.latency = 0;

    m_audioOut.channel_count = numOutputs;
    m_audioOut.data32 = outputs;
    m_audioOut.constant_mask = 0;
    m_audioOut.latency = 0;

    buffer[0] = outputs[0];
    buffer[1] = outputs[1];
}

void MidiFilePlayer::activate(const std::int32_t sampleRate, const std::int32_t blockSize)
{
    m_sampleRate = sampleRate;
    m_bufferSize = blockSize;
}

void MidiFilePlayer::deactivate() {}

void MidiFilePlayer::startProcessing()
{
    Node::startProcessing();
    m_isStarting = true;
    m_shouldStop = false;
}

void MidiFilePlayer::stopProcessing()
{
    m_isStarting = true;
    m_shouldStop = false;
}

void MidiFilePlayer::processNoteRawMidi(int /*sampleOffset*/, const std::vector<unsigned char>& /*data*/) {}

void MidiFilePlayer::process(const clap_process& process)
{
    clap_event_transport transport_event = {};
    std::memcpy(&transport_event, process.transport, sizeof(clap_event_transport));

    m_process.transport = &transport_event;
    m_process.frames_count = m_bufferSize;

    m_process.in_events = m_evIn.clapInputEvents();
    m_process.out_events = m_evOut.clapOutputEvents();

    m_process.audio_inputs = &m_audioIn;
    m_process.audio_inputs_count = 1;
    m_process.audio_outputs = &m_audioOut;
    m_process.audio_outputs_count = 1;

    m_evOut.clear();

    m_bpm = m_process.transport->tempo;
    m_secondsPerBeat = (60 / m_bpm);
    auto currentBeat = (static_cast<double>(m_process.transport->song_pos_beats) / CLAP_BEATTIME_FACTOR);

    {
        while (currentBeat >= m_lengthInBeats)
            currentBeat -= m_lengthInBeats;

        if (m_process.transport->flags & CLAP_TRANSPORT_IS_PLAYING && !status.load().isBypassed)
        {
            if (!m_lastIsPlaying)
            {
                m_lastIsPlaying = true;
                std::cout << "starting: " << currentBeat << std::endl;
                setPlayHeadPosition(currentBeat);
            }
        }
        else
        {
            if (m_lastIsPlaying)
            {
                m_lastIsPlaying = false;
                std::cout << "stop, sending all note offs CC " << currentBeat << std::endl;
                for (uint8_t i = 0; i < 128; ++i)
                {
                    sendEvent(&m_process, 0, {0x90, i, 0}, false);
                }
            }

            return;
        }
    }

    {
        m_playHeadPositionInBeats = currentBeat;
        while (m_playHeadPositionInBeats >= m_lengthInBeats)
            m_playHeadPositionInBeats -= m_lengthInBeats;

        const int bufferStartPositionInSamples = static_cast<int>(std::round(m_playHeadPositionInBeats * m_sampleRate * m_secondsPerBeat));
        const int bufferEndPositionInSamples = bufferStartPositionInSamples + m_bufferSize;
        double bufferEndPositionInBeats = bufferEndPositionInSamples / m_sampleRate / m_secondsPerBeat;

        // printf("\033[0m:: %.8f - %.8f   -   %.8d - %.8d\n",
        //        m_playHeadPositionInBeats,
        //        bufferEndPositionInBeats,
        //        bufferStartPositionInSamples,
        //        bufferEndPositionInSamples);

        for (; m_nextEventIndex < m_events.size(); ++m_nextEventIndex)
        {
            const auto& ev = m_events[m_nextEventIndex];
            if (ev.position >= bufferEndPositionInBeats)
                break;

            const int positionInSamples = static_cast<int>(std::round(ev.position * m_sampleRate * m_secondsPerBeat));
            sendEvent(&m_process, positionInSamples - bufferStartPositionInSamples, {ev.msg[0], ev.msg[1], ev.msg[2]});
        }

        if (bufferEndPositionInBeats >= m_lengthInBeats)
        {
            bufferEndPositionInBeats -= m_lengthInBeats;
            const auto offsetInBeats = m_lengthInBeats - m_playHeadPositionInBeats;
            const int offsetInSamples = static_cast<int>(std::round(offsetInBeats * m_sampleRate * m_secondsPerBeat));

            m_playHeadPositionInBeats = 0.0;
            m_nextEventIndex = 0;

            for (; m_nextEventIndex < m_events.size(); ++m_nextEventIndex)
            {
                const auto& ev = m_events[m_nextEventIndex];
                if (ev.position >= bufferEndPositionInBeats)
                    break;

                const int positionInSamples = static_cast<int>(std::round(ev.position * m_sampleRate * m_secondsPerBeat));
                sendEvent(&m_process, offsetInSamples + positionInSamples, {ev.msg[0], ev.msg[1], ev.msg[2]});
            }
        }
    }

    float** input = m_process.audio_inputs[0].data32;
    float** output = m_process.audio_outputs[0].data32;
    const auto outputChannelsCount = m_process.audio_outputs->channel_count;

    auto event = m_process.in_events;
    auto eventsSize = event->size(event);

    const clap_event_header_t* nextEvent{nullptr};
    uint32_t nextEventIndex{0};
    if (eventsSize != 0)
    {
        nextEvent = event->get(event, nextEventIndex);
    }

    for (uint32_t index = 0; index < m_process.frames_count; index++)
    {
        while (nextEvent && nextEvent->time == index)
        {
            // const auto gainValue = reinterpret_cast<const clap_event_param_value*>(nextEvent);

            if (nextEvent->space_id != CLAP_CORE_EVENT_SPACE_ID || nextEvent->type != CLAP_EVENT_MIDI)
                continue;

            auto* ev = (const clap_event_midi*)nextEvent;
            if (ev->data[0] == 0 && ev->data[1] == 0 && ev->data[2] == 0)
            {
                std::cout << "stop, sending all note offs B" << std::endl;
                for (std::uint8_t i = 0; i < 128; ++i)
                {
                    sendEvent(&m_process, nextEvent->time, {0x90, i, 0});
                }
            }

            nextEventIndex++;
            nextEvent = (nextEventIndex >= eventsSize) ? nullptr : event->get(event, nextEventIndex);
        }

        for (uint32_t channel = 0; channel < outputChannelsCount; ++channel)
            output[channel][index] = input[channel][index];
    }

    m_evIn.clear();

    if (status.load().isBypassed)
    {
        for (uint8_t i = 0; i < 128; ++i)
        {
            sendEvent(&m_process, 0, {0x90, i, 0}, false);
        }
    }
}

float MidiFilePlayer::outputVolume() const
{
    return m_outputVolume;
}

void MidiFilePlayer::setOutputVolume(float /*newOutputVolume*/) {}

bool MidiFilePlayer::isByPassed() const
{
    return Node::isByPassed();
}

void MidiFilePlayer::setIsByPassed(const bool newValue)
{
    auto status_ = status.load();
    if (newValue == status_.isBypassed)
        return;

    status_.isBypassed = newValue;
    status.store(status_);
    emit isByPassedChanged();
}

const QString& MidiFilePlayer::filePath() const
{
    return m_filePath;
}

void MidiFilePlayer::setFilePath(const QString& newFilePath)
{
    const QString trimmedFilePath = newFilePath.startsWith("file:")? newFilePath.mid(7) : newFilePath;
    if (trimmedFilePath == m_filePath)
        return;

    ++pendingTopologyChanges;

    m_filePath = trimmedFilePath;

    QTimer::singleShot(700, this, [this]()
    {
        MIDI_FILE* mf = midiFileOpen(m_filePath.toStdString().c_str());
        if (!mf)
            throw std::runtime_error{"Could not open file"};

        MIDI_MSG msg = {};

        const int ticksPerBeat = midiFileGetPPQN(mf);

        midiReadInitMessage(&msg);
        if (midiReadGetNumTracks(mf) != 1)
            printf("warning: file has more than one channel, other will be ignored.\n");

        m_events.clear();
        while (midiReadGetNextMessage(mf, 0, &msg))
        {
            if (msg.data_sz != 3)
                continue;

            const double positionInBeats =
                static_cast<double>(msg.dwAbsPos) / static_cast<double>(ticksPerBeat);

            m_events.push_back({ positionInBeats, { msg.data[0], msg.data[1], msg.data[2] } });
        }

        m_lengthInBeats =
            static_cast<double>(msg.dwAbsPos) / static_cast<double>(ticksPerBeat);
        m_lengthInBeats = std::ceil(m_lengthInBeats);

        if (m_lengthInBeats == static_cast<double>(msg.dwAbsPos) / static_cast<double>(ticksPerBeat))
        {
            for (auto& ev : m_events)
            {
                if (ev.position == m_lengthInBeats)
                    ev.position -= 0.00000001;
            }
        }

        midiReadFreeMessage(&msg);
        midiFileClose(mf);

        setPlayHeadPosition(m_playHeadPositionInBeats);
    });
}

QJsonObject MidiFilePlayer::getState() const
{
    QJsonObject state;
    state["type"] = "MidiFilePlayer";
    state["name"] = m_name;
    state["filePath"] = m_filePath;
    state["nodes"] = {};

    return state;
}

void MidiFilePlayer::loadState(const QJsonObject& stateToLoad)
{
    m_name = stateToLoad["name"].toString();
    setFilePath(stateToLoad["filePath"].toString());
    // m_filePath = stateToLoad["filePath"].toString();
}

void MidiFilePlayer::setPlayHeadPosition(const double positionInBeats)
{
    m_playHeadPositionInBeats = positionInBeats;

    for (m_nextEventIndex = 0; m_nextEventIndex < m_events.size(); ++m_nextEventIndex)
    {
        const auto& ev = m_events[m_nextEventIndex];
        if (ev.position >= m_playHeadPositionInBeats)
            break;

        // printEvent(Color::Red, ev);
    }
}

void MidiFilePlayer::sendEvent(const clap_process* process, const uint32_t sampleOffset, const std::array<uint8_t, 3> message, const bool shouldPrint)
{
    if (shouldPrint)
    {
        const uint8_t messageType = message[0] & 0xF0;
        const uint8_t channel = message[0] & 0x0F;

        switch (messageType)
        {
        case 0x80:
            std::cout << "OffA " << +message[1] << " " << sampleOffset << "\n";
            activeNotes[message[1]] = false;
            break;
        case 0x90:
            if (message[2] == 0)
            {
                std::cout << "::Offb: " << +message[0] << " " << +message[1] << " " << +message[2] << std::endl;
                activeNotes[message[1]] = false;
            }
            else
            {
                std::cout << "On   " << +message[1] << " " << sampleOffset << "\n";
                activeNotes[message[1]] = true;
            }

            break;
        case 0xA0:
            std::cout << "Polyphonic Aftertouch, Channel " << (int)channel
                      << ", Note: " << +message[1]
                      << ", Pressure: " << +message[2] << "\n";
            break;
        case 0xB0:
            std::cout << "Control Change, Channel " << (int)channel
                      << ", Controller: " << +message[1]
                      << ", Value: " << +message[2] << "\n";
            break;
        case 0xC0:
            std::cout << "Program Change, Channel " << (int)channel
                      << ", Program: " << +message[1] << "\n";
            break;
        case 0xD0:
            std::cout << "Channel Aftertouch, Channel " << (int)channel
                      << ", Pressure: " << +message[1] << "\n";
            break;
        case 0xE0:
            std::cout << "Pitch Bend, Channel " << (int)channel
                      << ", Value: " << ((message[2] << 7) | +message[1]) << "\n";
            break;
        default:
            break;
        }
    }

    const clap_event_midi ev{
        .header{
            .size = sizeof(ev),
            .time = sampleOffset,
            .space_id = CLAP_CORE_EVENT_SPACE_ID,
            .type = CLAP_EVENT_MIDI,
            .flags = 0
        },
        .port_index = 0,
        .data{ message[0], message[1], message[2] }
    };

    process->out_events->try_push(process->out_events, &ev.header);
}
