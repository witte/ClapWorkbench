#include "App.h"
#include <QBuffer>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include "AppInfo.h"
#include "Utils.h"
#include "Nodes/PluginHost.h"
#include "Components/PluginQuickView.h"
#include "ParameterGui.h"
#include "NodeGui.h"
#include "MidiFilePlayerGui.h"


QString getViewTitleFromSessionName(const QString& filePath)
{
    const QFileInfo fileInfo(filePath);
    QString title = "Clap Workbench - ";
    title += fileInfo.completeBaseName();

    return title;
}

App* m_instance = nullptr;

App* App::instance()
{
    return m_instance;
}

App::App(int& argc, char** argv) : QGuiApplication(argc, argv)
{
    m_instance = this;

    qmlRegisterType<NodeGui>("Nodes", 1, 0, "NodeGui");
    qmlRegisterType<MidiFilePlayerGui>("Nodes", 1, 0, "MidiFilePlayerGui");
    // qmlRegisterType<ParameterGui>("Nodes", 1, 0, "ParameterGui");

    m_fileSystemWatcher.addPath(AppInfo::qmlFolderPath);
    connect(&m_fileSystemWatcher, &RecursiveFileSystemWatcher::directoryChanged,
        this, &App::reloadQml);

    connect(&m_qmlEngine, &QQmlApplicationEngine::objectCreationFailed,
        this, []() { exit(-1); },
        Qt::QueuedConnection
    );

    if (const int fontId = QFontDatabase::addApplicationFont(
        ":/qml/Components/icons.ttf");
        fontId == -1)
    {
        qWarning() << "Failed to load icons font, expect some odds things to appear";
    }

    const QSettings settings{"witte", "ClapWorkbench"};

    if (const auto lastLoadedSession = settings.value("lastLoadedSession").toString();
        !lastLoadedSession.isEmpty())
    {
        loadSession(lastLoadedSession);
    }

    const bool isEngineRunning = settings.value("audioEngine/isRunning", false).toBool();
    m_audioEngine.setIsActivated(isEngineRunning);

    constexpr int width = 1200;
    constexpr int height = 800;

    const QRect screenGeometry = primaryScreen()->availableGeometry();
    const int x = (screenGeometry.width()  - width) / 2;
    const int y = (screenGeometry.height() - height) / 2;

    m_qmlEngine.rootContext()->setContextProperty("app", this);
    m_qmlEngine.rootContext()->setContextProperty("audioEngine", &m_audioEngine);

    reloadQml();

    connect(&m_mainView, &QQuickView::closing, this, []() { exit(); });

    const auto geometry = settings.value("mainWindow/geometry",
        QRect{x, y, width, height}).toRect();

    m_mainView.setGeometry(geometry);
    m_mainView.setMinimumWidth(480);
    m_mainView.setMinimumHeight(320);

    m_mainView.show();
}

App::~App()
{
    QSettings settings{"witte", "ClapWorkbench"};
    const auto geomm = m_mainView.geometry();

    settings.setValue("mainWindow/geometry", geomm);
    settings.setValue("audioEngine/isRunning", m_audioEngine.isActivated());
    settings.setValue("lastLoadedSession", m_currentSessionPath);
}

bool App::isNewSession() const
{
    return m_currentSessionPath.isEmpty();
}

void App::newSession()
{
    m_audioEngine.loadSession("");

    m_currentSessionPath = "";
    m_mainView.setTitle("Clap Workbench - new session");
}

void App::saveSession()
{
    saveSession(m_currentSessionPath);
}

void App::saveSession(const QString& path)
{
    const auto state = m_audioEngine.rootNode()->getState();

    const QJsonDocument jsonDoc(state);
    QFile file(path.startsWith("file://")? path.mid(7) : path);
    if (!file.open(QIODevice::WriteOnly))
    {
        qWarning() << "Failed to open file for writing:" << path;
        return;
    }

    file.write(jsonDoc.toJson());

    m_currentSessionPath = path;
    m_mainView.setTitle(getViewTitleFromSessionName(m_currentSessionPath));
}

void App::loadSession(const QString& path)
{
    m_audioEngine.loadSession(path);

    m_currentSessionPath = path;
    m_mainView.setTitle(getViewTitleFromSessionName(m_currentSessionPath));
}

void App::openPluginBrowserWindow(Node* node, Node* pluginHostToLoadInto)
{
    auto* pluginBrowserView = new QQuickView(&m_qmlEngine, nullptr);
    pluginBrowserView->setColor(Qt::transparent);
    pluginBrowserView->setFlags(pluginBrowserView->flags() | Qt::FramelessWindowHint | Qt::Window | Qt::WindowStaysOnTopHint);
    pluginBrowserView->setInitialProperties({
        { "channelStrip", QVariant::fromValue(node) },
        { "plugin", QVariant::fromValue(pluginHostToLoadInto) }
    });

    QString browserFilePath = AppInfo::qmlFolderPath;
    browserFilePath += "/Components/PluginBrowserWindow.qml";

    pluginBrowserView->setSource(browserFilePath);
    pluginBrowserView->show();

    connect(pluginBrowserView, &QQuickView::closing, this, [pluginBrowserView]()
    {
        pluginBrowserView->deleteLater();
    });

    connect(this, &QGuiApplication::focusWindowChanged,
        this, [pluginBrowserView](const QWindow* newFocusWindow)
    {
        if (newFocusWindow == pluginBrowserView)
            return;

        pluginBrowserView->close();
    }, Qt::SingleShotConnection);
}

void App::reloadQml()
{
    m_mainView.setSource(QUrl());
    m_qmlEngine.clearComponentCache();

    QString mainComponentFilePath = AppInfo::qmlFolderPath;
    mainComponentFilePath += "/Main.qml";

    m_mainView.setSource(QUrl(mainComponentFilePath));
}

bool App::notify(QObject* object, QEvent* event)
{
    if (event->type() != QEvent::KeyPress || !NodeGui::hoveredNodeGui)
        return QGuiApplication::notify(object, event);

    const auto* keyEvent = dynamic_cast<QKeyEvent*>(event);

    if (auto* focusObject = QGuiApplication::focusObject();
        focusObject && focusObject->metaObject()->className() == QString("QQuickTextInput"))
    {
        if (keyEvent->key() == Qt::Key_Escape)
        {
            focusObject->setProperty("focus", false);
        }

        return QGuiApplication::notify(object, event);
    }

    auto* node = NodeGui::hoveredNodeGui->node();
    if (!node)
        return QGuiApplication::notify(object, event);

    if (keyEvent->isAutoRepeat())
        return QGuiApplication::notify(object, event);

    if (keyEvent->key() == Qt::Key_A)
    {
        if (node->type() == Node::Type::PluginHost)
        {
            node = dynamic_cast<Node*>(node->parent());

            openPluginBrowserWindow(node, nullptr);
        }
        else if (node->type() == Node::Type::ChannelStrip)
        {
            // TODO: set index
            if (NodeGui::hoveredNodeGui->placementInfo() == "pluginsList")
            {
                openPluginBrowserWindow(node, nullptr);
            }
            else
            {
                if (keyEvent->modifiers() & Qt::ShiftModifier)
                {
                    node->addNode({});
                    qDebug() << node->name() << true;
                }
                else
                {
                    if (node->parent())
                        node = dynamic_cast<Node*>(node->parent());

                    node->addNode({});
                    qDebug() << node->name() << false;
                }

                return true;
            }
        }
    }
    else if (keyEvent->key() == Qt::Key_Q)
    {
        auto* parent = dynamic_cast<Node*>(node->parent());
        if (!parent)
            return QGuiApplication::notify(object, event);

        parent->removeNode(node, NodeGui::hoveredNodeGui->placementInfo());
        return true;
    }

    return QGuiApplication::notify(object, event);
}
