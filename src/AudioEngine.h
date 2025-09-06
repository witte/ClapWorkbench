#pragma once
#include <QObject>
#include "Nodes/Node.h"
#include "Nodes/ChannelStrip.h"
#include "PluginManager.h"
#include "Utils/RecursiveFileSystemWatcher.h"


typedef unsigned int RtAudioStreamStatus;
class RtAudio;
class RtMidiIn;
class PluginInstanceWindow;
class QUndoStack;
class QAction;
class QQuickView;


class AudioEngine final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PluginManager* pluginManager READ pluginManager CONSTANT)
    Q_PROPERTY(bool isActivated READ isActivated WRITE setIsActivated NOTIFY isActivatedChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying WRITE setIsPlaying NOTIFY isPlayingChanged)
    Q_PROPERTY(Node* rootNode READ rootNode NOTIFY rootNodeChanged)
    Q_PROPERTY(double bpm READ bpm WRITE setBpm NOTIFY bpmChanged)


  public:
    static AudioEngine* instance();

    explicit AudioEngine(QObject* parent = nullptr);
    ~AudioEngine() override;

    [[nodiscard]] PluginManager* pluginManager() const;

    void activate();
    void requestDeactivate();
    void deactivate();

    void pause();

    void loadSession(const QString& path);

    [[nodiscard]] Node* rootNode() const { return m_rootNode; }
    [[nodiscard]] QList<Node*> channelStrips() const { return m_rootNode? m_rootNode->channels() : QList<Node*>{}; }

    [[nodiscard]] bool isActivated() const;
    void setIsActivated(bool newIsActivated);

    [[nodiscard]] bool isPlaying() const;
    void setIsPlaying(bool newIsPlaying);

    [[nodiscard]] double bpm() const;
    void setBpm(double newBpm);

    [[nodiscard]] QUndoStack& undoStack() const { return *m_undoStack; }

    uint64_t currentSample = 0;


  public slots:
    void addNewChannelStrip();
    void unload(Node* pluginToUnload);
    void undo() const;


  signals:
    void rootNodeChanged();
    void isActivatedChanged();
    void isPlayingChanged();
    void bpmChanged();

    void readyToStop();
    void readyToDeactivate();


  private:
    std::atomic<Status> m_status;

    static int audioCallback(void* outputBuffer,
                             void* inputBuffer,
                             unsigned int frameCount,
                             double /*streamTime*/,
                             RtAudioStreamStatus /*status*/,
                             void* data);

    std::atomic<double> m_bpm = 120.0;
    int m_sampleRate = 48000;
    unsigned int m_bufferSize = 4096;
    std::unique_ptr<RtAudio> m_audio;
    std::unique_ptr<RtMidiIn> m_midiIn;
    std::vector<unsigned char> m_midiInBuffer;

    int m_inputChannelCount = 0;
    int m_outputChannelCount = 0;

    ChannelStrip* m_rootNode = nullptr;

    QUndoStack* m_undoStack = nullptr;
    double m_gestureInitialValue = 0.0;

    RecursiveFileSystemWatcher m_pluginWatcher;
};
