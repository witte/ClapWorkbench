#pragma once
#include "Node.h"
#include "PluginHost.h"
#include <QJsonObject>


class ChannelStrip final : public Node
{
    Q_OBJECT
    Q_PROPERTY(QList<Node*> channels READ channels NOTIFY channelsChanged)
    Q_PROPERTY(float outputVolume READ outputVolume WRITE setOutputVolume NOTIFY outputVolumeChanged)

  public:
    explicit ChannelStrip(Node* parent);
    ~ChannelStrip() override;

    void setPorts(int numInputs, float** inputs, int numOutputs, float** outputs) override;
    void activate(std::int32_t sampleRate, std::int32_t blockSize) override;
    void deactivate() override;

    void startProcessing() override;
    void stopProcessing() override;

    void processNoteRawMidi(int sampleOffset, const std::vector<unsigned char>& data) override;
    void process(const clap_process& process) override;

    [[nodiscard]] QJsonObject getState() const override;
    void loadState(const QJsonObject& stateToLoad) override;

    [[nodiscard]] QList<Node*> channels() const { return m_channels; }

    [[nodiscard]] float outputVolume() const;
    void setOutputVolume(float newOutputVolume);


  signals:
    void channelsChanged();
    void outputVolumeChanged();


  public slots:
    void addNode(const QJsonObject& state) override;
    void removeNode(Node* nodeToRemove, const QString&) override;

    void load(PluginHost* plugin, const QString& path, int pluginIndex);
    void reorder(int from, int to);


  public:
    QList<Node*> m_channels;
    std::atomic<float> m_outputVolume = 0.7f;

    unsigned int m_bufferSize = 4096;
};
