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


class AudioEngine final : public QObject, public BaseHost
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


    [[nodiscard]] bool threadCheckIsMainThread() const noexcept override;
    [[nodiscard]] bool threadCheckIsAudioThread() const noexcept override;


    std::atomic<bool> m_isPlaying = false;
    int64_t currentSample = 0;
    double beatsPerBuffer = 0.0;
    double songPosBeats = 0.0;


  public slots:
    void stop();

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
    unsigned int m_sampleRate = 48000;
    unsigned int m_bufferSize = 1024;
    std::unique_ptr<RtAudio> m_audio;
    std::unique_ptr<RtMidiIn> m_midiIn;
    std::vector<unsigned char> m_midiInBuffer;

    int m_inputChannelCount = 0;
    int m_outputChannelCount = 0;

    clap_process m_process{};

    ChannelStrip* m_rootNode = nullptr;

    QUndoStack* m_undoStack = nullptr;
    double m_gestureInitialValue = 0.0;

    RecursiveFileSystemWatcher m_pluginWatcher;



    bool implementsAudioPorts() const noexcept override { return true; }
    bool audioPortsIsRescanFlagSupported(uint32_t /*flag*/) noexcept override { return false; }
    void audioPortsRescan(uint32_t /*flags*/) noexcept override {}

    // clap_host
    void requestRestart() noexcept override {}
    void requestProcess() noexcept override {}
    void requestCallback() noexcept override {}

    // // clap_host_gui
    bool implementsGui() const noexcept override { return true; }
    // void guiResizeHintsChanged() noexcept override;
    bool guiRequestResize(uint32_t width, uint32_t height) noexcept override;
    // bool guiRequestShow() noexcept override;
    // bool guiRequestHide() noexcept override;
    // void guiClosed(bool wasDestroyed) noexcept override;

    // // clap_host_log
    bool implementsLog() const noexcept override { return true; }
    void logLog(clap_log_severity severity, const char* message) const noexcept override;

    // clap_host_params
    bool implementsParams() const noexcept override { return true; }
    void paramsRescan(clap_param_rescan_flags /*flags*/) noexcept override {}
    void paramsClear(clap_id /*paramId*/, clap_param_clear_flags /*flags*/) noexcept override {}
    void paramsRequestFlush() noexcept override {}

    // // clap_host_posix_fd_support
    // bool implementsPosixFdSupport() const noexcept override { return true; }
    // bool posixFdSupportRegisterFd(int fd, clap_posix_fd_flags_t flags) noexcept override;
    // bool posixFdSupportModifyFd(int fd, clap_posix_fd_flags_t flags) noexcept override;
    // bool posixFdSupportUnregisterFd(int fd) noexcept override;

    // // clap_host_remote_controls
    // bool implementsRemoteControls() const noexcept override { return true; }
    // void remoteControlsChanged() noexcept override;
    // void remoteControlsSuggestPage(clap_id pageId) noexcept override;

    // // clap_host_state
    bool implementsState() const noexcept override { return true; }
    // void stateMarkDirty() noexcept override;

    // // clap_host_timer_support
    // bool implementsTimerSupport() const noexcept override { return true; }
    // bool timerSupportRegisterTimer(uint32_t periodMs, clap_id *timerId) noexcept override;
    // bool timerSupportUnregisterTimer(clap_id timerId) noexcept override;

    // bool implementsTail() const noexcept override { return true; }
    // void tailChanged() noexcept override;

    // // clap_host_thread_check
    // // bool threadCheckIsMainThread() const noexcept override;
    // // bool threadCheckIsAudioThread() const noexcept override;

    // // clap_host_thread_pool
    // bool implementsThreadPool() const noexcept override { return true; }
    // bool threadPoolRequestExec(uint32_t numTasks) noexcept override;
};
