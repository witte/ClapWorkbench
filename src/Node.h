#pragma once
#include <QObject>
#include <qqmlintegration.h>
#include <vector>


class Node : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)

  public:
    explicit Node(QObject* parent = nullptr);
    ~Node() override;

    [[nodiscard]] QString name() const;
    void setName(const QString& name);

    virtual void setPorts(int numInputs, float** inputs, int numOutputs, float** outputs) = 0;
    virtual void activate(std::int32_t sampleRate, std::int32_t blockSize) = 0;
    virtual void deactivate() = 0;

    virtual void startProcessing() = 0;
    virtual void stopProcessing() = 0;

    virtual void processNoteRawMidi(int sampleOffset, const std::vector<unsigned char>& data) = 0;
    virtual void process() = 0;


  signals:
    void nameChanged(const QString& name);


  private:
    QString m_name;
};
