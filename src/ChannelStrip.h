#pragma once
#include "Node.h"
#include "PluginHost.h"


class ChannelStrip : public Node
{
    Q_OBJECT
    Q_PROPERTY(QList<PluginHost*> plugins READ plugins NOTIFY pluginsChanged)
    Q_PROPERTY(float outputVolume READ outputVolume WRITE setOutputVolume NOTIFY outputVolumeChanged)
    QML_ELEMENT

  public:
    explicit ChannelStrip(QObject* parent = nullptr);
    ~ChannelStrip() override;

    void setPorts(int numInputs, float** inputs, int numOutputs, float** outputs) override;
    void activate(std::int32_t sampleRate, std::int32_t blockSize) override;
    void deactivate() override;

    void startProcessing() override;
    void stopProcessing() override;

    void processNoteRawMidi(int sampleOffset, const std::vector<unsigned char>& data) override;
    void process() override;

    [[nodiscard]] QList<PluginHost*> plugins() const;

    void clearNodes();

    [[nodiscard]] float outputVolume() const;
    void setOutputVolume(float newOutputVolume);

  signals:
    void pluginsChanged();
    void pluginHostReloaded(PluginHost* pluginHost);
    void pluginHostRemoved(PluginHost* pluginHost);

    void outputVolumeChanged();

  public slots:
    void load(PluginHost* plugin, const QString& path, int pluginIndex);
    void reorder(int from, int to);

  public:
    std::atomic<ocp::Status> m_status = ocp::Status::Running;
    std::atomic<float> m_outputVolume = 0.7f;
    QList<PluginHost*> nodes;
    unsigned int m_bufferSize = 4096;
    float* m_outputBuffer[2] = {nullptr, nullptr};
};
