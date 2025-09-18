#pragma once
#include "Node.h"
#include "PluginHost.h"
// #include <MidiFile.h>


class MidiFilePlayer : public Node
{
    Q_OBJECT
    Q_PROPERTY(float outputVolume READ outputVolume WRITE setOutputVolume NOTIFY outputVolumeChanged)
    Q_PROPERTY(QString filePath READ filePath WRITE setFilePath NOTIFY filePathChanged)

  public:
    explicit MidiFilePlayer(Node* parent);
    ~MidiFilePlayer() override;

    void setPorts(int numInputs, float** inputs, int numOutputs, float** outputs) override;
    void activate(std::int32_t sampleRate, std::int32_t blockSize) override;
    void deactivate() override;

    void startProcessing() override;
    void stopProcessing() override;

    void processNoteRawMidi(int sampleOffset, const std::vector<unsigned char>& data) override;
    void process(const clap_process& process) override;

    [[nodiscard]] float outputVolume() const;
    void setOutputVolume(float newOutputVolume);

    [[nodiscard]] bool isByPassed() const override;
    void setIsByPassed(bool newValue) override;

    [[nodiscard]] const QString& filePath() const;
    void setFilePath(const QString& newFilePath);

    [[nodiscard]] QJsonObject getState() const override;
    void loadState(const QJsonObject& stateToLoad) override;


  signals:
    void outputVolumeChanged();
    void filePathChanged();


  public:
    struct Event
    {
        double position;
        std::array<std::uint8_t, 3> msg;
    };

    void setPlayHeadPosition(double positionInBeats);

    std::atomic<Status> m_status;
    std::atomic<float> m_outputVolume = 0.7f;

    clap_audio_buffer m_audioIn = {};
    clap_audio_buffer m_audioOut = {};

    QString m_filePath;

    // unsigned int m_bufferSize = 4096;

    std::vector<Event> m_events;
    double m_sampleRate = 48000;
    int m_bufferSize = 4800;

    double m_bpm = 120;
    double m_secondsPerBeat = (60 / m_bpm);

    double m_lengthInBeats = 0.0;
    int m_playHeadPositionInSamples = 0;
    double m_playHeadPositionInBeats = 0.0;
    unsigned long m_nextEventIndex = 0;

    // smf::MidiFile midifile;
    // double m_sampleRate = 48000.0;
    // double m_latestLoopBeginning = 0.0;
    // double m_tpq = 0.0;
    // double m_currentTick = 0.0;
    // double m_fileLengthInSeconds = 0.0;
    // double m_fileLengthInTicks = 0.0;
    // uint64_t m_currentSample = 0;
    // int m_currentEventIndex = 0;
    bool m_lastIsPlaying = false;
    bool m_isStarting = false;
    bool m_shouldStop = false;

    std::bitset<128> activeNotes;

    void sendEvent(const clap_process* process, uint32_t sampleOffset, std::array<uint8_t, 3> message, bool shouldPrint = false);
};
