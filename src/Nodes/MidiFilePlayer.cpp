#include "MidiFilePlayer.h"
#include "AudioEngine.h"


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

void MidiFilePlayer::activate(std::int32_t sampleRate, std::int32_t blockSize)
{
    qDebug() << "MidiFilePlayer::activate";
    m_sampleRate = sampleRate;
    m_bufferSize = blockSize;

    midifile = smf::MidiFile{};
    if (!midifile.read(m_filePath.toStdString()))
    {
        std::cerr << "Failed to read MIDI file!" << std::endl;
    }

    midifile.joinTracks();
    m_tpq = midifile.getTicksPerQuarterNote();
    m_fileLengthInSeconds = std::ceil(midifile.getFileDurationInQuarters());
    m_fileLengthInTicks = m_fileLengthInSeconds * m_tpq;

    m_currentSample = 0;
    m_currentEventIndex = 0;
}

void MidiFilePlayer::deactivate() {}

void MidiFilePlayer::startProcessing()
{
    Node::startProcessing();
    qDebug() << "MidiFilePlayer::startProcessing";
    m_isStarting = true;
    m_shouldStop = false;
}

void MidiFilePlayer::stopProcessing()
{
    m_isStarting = true;
    m_shouldStop = false;
}

void MidiFilePlayer::processNoteRawMidi(int /*sampleOffset*/, const std::vector<unsigned char>& /*data*/) {}

void MidiFilePlayer::process(const clap_process&)
{
    clap_event_transport transport_event = {};
    transport_event.header.size = sizeof(clap_event_transport);
    transport_event.header.time = 0;
    transport_event.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    transport_event.header.type = CLAP_EVENT_TRANSPORT;
    transport_event.header.flags = 0;

    transport_event.flags = CLAP_TRANSPORT_HAS_TEMPO |
                            CLAP_TRANSPORT_HAS_BEATS_TIMELINE;

    if (AudioEngine::instance()->isPlaying())
        transport_event.flags |= CLAP_TRANSPORT_IS_PLAYING;

    m_process.frames_count = m_bufferSize;

    transport_event.song_pos_beats =
        static_cast<clap_beattime>(std::round(CLAP_BEATTIME_FACTOR * AudioEngine::instance()->songPosBeats));
    transport_event.song_pos_seconds = AudioEngine::instance()->currentSample / m_sampleRate;

    transport_event.tempo = AudioEngine::instance()->bpm();
    transport_event.tempo_inc = 0.0;

    m_process.transport = &transport_event;

    m_process.in_events = m_evIn.clapInputEvents();
    m_process.out_events = m_evOut.clapOutputEvents();

    m_process.audio_inputs = &m_audioIn;
    m_process.audio_inputs_count = 1;
    m_process.audio_outputs = &m_audioOut;
    m_process.audio_outputs_count = 1;

    m_evOut.clear();

    {
        auto currentBeat = (static_cast<double>(m_process.transport->song_pos_beats) / CLAP_BEATTIME_FACTOR);

        while (currentBeat >= m_fileLengthInSeconds)
            currentBeat -= m_fileLengthInSeconds;

        double currentTick = currentBeat * m_tpq;
        const double ppqPerSample = m_tpq / (60.0 / m_process.transport->tempo * m_sampleRate);

        if (m_process.transport->flags & CLAP_TRANSPORT_IS_PLAYING && !status.load().isBypassed)
        {
            if (!m_lastIsPlaying)
            {
                std::cout << "starting: " << currentBeat << std::endl;
                for (uint8_t i = 0; i < 128; ++i)
                {
                    sendEvent(&m_process, 0, {0x90, i, 0}, false);
                }

                m_lastIsPlaying = true;
                currentTick -= ppqPerSample;
                m_currentEventIndex = 0;

                while (m_currentEventIndex < midifile[0].getEventCount())
                {
                    if (const auto& midiEv = midifile[0][m_currentEventIndex];
                        midiEv.tick > currentTick)
                    {
                        break;
                    }

                    ++m_currentEventIndex;
                }

                currentTick += ppqPerSample;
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

        for (uint32_t i = 0; i < m_process.frames_count; ++i)
        {
            currentTick += ppqPerSample;

            while (m_currentEventIndex < midifile[0].getEventCount())
            {
                smf::MidiEvent& midiEv = midifile[0][m_currentEventIndex];
                // std::cout << ". " << midiEv.tick << " " << (currentTick - ppqPerSample) << std::endl;
                if (midiEv.tick < (currentTick - ppqPerSample))
                {
                    ++m_currentEventIndex;
                    continue;
                }

                if (midiEv.tick >= currentTick)
                    break;

                sendEvent(&m_process, i, { midiEv[0], midiEv[1], midiEv[2]});
                ++m_currentEventIndex;
            }

            if (currentTick >= m_fileLengthInTicks)
            {
                m_currentEventIndex = 0;
                currentTick -= m_fileLengthInTicks;
            }

            ++m_currentSample;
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
                for (int i = 0; i < 128; ++i)
                {
                    sendEvent(&m_process, nextEvent->time, {0x90, 0, 0});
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

void MidiFilePlayer::setFilePath(const QString& /*newFilePath*/) {}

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
    m_filePath = stateToLoad["filePath"].toString();
}

void MidiFilePlayer::sendEvent(const clap_process* process, const uint32_t sampleOffset, const std::array<uint8_t, 3> message, const bool shouldPrint)
{
    if (shouldPrint)
    {
        uint8_t messageType = message[0] & 0xF0;
        uint8_t channel = message[0] & 0x0F;

        switch (messageType)
        {
        case 0x80:
            std::cout << "OffA " << +message[1] << "\n";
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
                std::cout << "On   " << +message[1] << "\n";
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
