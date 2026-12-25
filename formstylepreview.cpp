#include "formstylepreviewconstants.h"
#include "formstylepreviewtr.h"

#include <coreplugin/actionmanager/actioncontainer.h>
#include <coreplugin/actionmanager/actionmanager.h>
#include <coreplugin/actionmanager/command.h>
#include <coreplugin/coreconstants.h>
#include <coreplugin/icontext.h>
#include <coreplugin/icore.h>

#include <extensionsystem/iplugin.h>


#include <QAction>
#include <QMainWindow>
#include <QMenu>

#include <QtDesigner/QDesignerFormEditorInterface>
#include <QtDesigner/QDesignerFormWindowManagerInterface>
#include <QtDesigner/QDesignerFormWindowInterface>
#include <extensionsystem/pluginmanager.h>

#include <coreplugin/editormanager/editormanager.h>
#include <coreplugin/editormanager/ieditor.h>
#include <QTimer>
#include <QMessageBox>
#include <pluginoptionspage.h>
#include <utils/macroexpander.h>
#include <QDomDocument>
#include <QDirIterator>

using namespace Core;

namespace FormStylePreview::Internal {

class FormStylePreviewPlugin final : public ExtensionSystem::IPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QtCreatorPlugin" FILE "FormStylePreview.json")

public:
    FormStylePreviewPlugin() = default;

    ~FormStylePreviewPlugin() final
    {
        // Unregister objects from the plugin manager's object pool
        // Other cleanup, if needed.
        delete m_optionsPage;
    }

    PluginOptionsPage *m_optionsPage = nullptr;
    QString m_source;
    QStringList m_resolved_stylesheets;

    void initialize() final
    {
        // Set up this plugin's factories, if needed.
        // Register objects in the plugin manager's object pool, if needed. (rare)
        // Load settings
        // Add actions to menus
        // Connect to other plugins' signals
        // In the initialize function, a plugin can be sure that the plugins it
        // depends on have passed their initialize() phase.

        // If you need access to command line arguments or to report errors, use the
        //    Utils::Result<> IPlugin::initialize(const QStringList &arguments)
        // overload.

        ActionContainer *menu = ActionManager::createMenu(Constants::MENU_ID);
        menu->menu()->setTitle(Tr::tr("FormStylePreview"));
        ActionManager::actionContainer(Core::Constants::M_TOOLS)->addMenu(menu);

        ActionBuilder(this, Constants::ACTION_ID)
            .addToContainer(Constants::MENU_ID)
            .setText(Tr::tr("FormStylePreview Action"))
            .setDefaultKeySequence(Tr::tr("Ctrl+Alt+Meta+A"))
            .addOnTriggered(this, &FormStylePreviewPlugin::triggerAction);

        m_optionsPage = new PluginOptionsPage;
    }

    void extensionsInitialized() final
    {
        connect(Core::EditorManager::instance(),
                &Core::EditorManager::currentEditorChanged,
                this,
                &FormStylePreviewPlugin::onCurrentEditorChanged);
    }

    QWidget* getFormEditorContainer() {
        const auto forms = Core::ICore::mainWindow()->findChildren<QDesignerFormWindowInterface *>();
        for (QDesignerFormWindowInterface *formWindow : forms) {
            if (QWidget *container = formWindow->mainContainer()) {
                return formWindow;
            }
        }
        return nullptr;
    }

    void onCurrentEditorChanged(Core::IEditor *editor) {
        if (settings().disablePlugin.value()) {
            settings().statusValue.setText(QString("Plugin is temporarily disabled"));
            return;
        }
        if (!editor || QString::fromLatin1(typeid(*editor).name()).contains("FormWindowEditor") == false) {
            settings().statusValue.setText(QString("The currently open editor is not a form editor"));
            return;
        }
        QTimer::singleShot(200, [this]() {
            const QString myStyle = resolveActiveStylesheet();
            QWidget *container = getFormEditorContainer();
            if (container) container->setStyleSheet(myStyle);
        });
    }

    QString resolveQrcPath(const QString &qrcVirtualPath, const QString &projectDir)
    {
        if (!qrcVirtualPath.startsWith(":/"))
            return qrcVirtualPath;

        const QString target = qrcVirtualPath.mid(2); // getting rid of ":/"
        QDirIterator it(projectDir, {"*.qrc"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile qrcFile(it.next());
            if (!qrcFile.open(QIODevice::ReadOnly))
                continue;

            QDomDocument doc;
            if (!doc.setContent(&qrcFile))
                continue;

            const QString qrcDir = QFileInfo(qrcFile).absolutePath();
            const QDomNodeList resources = doc.elementsByTagName("qresource");
            for (int i = 0; i < resources.count(); ++i) {
                const QDomElement resElem = resources.at(i).toElement();
                QString prefix = resElem.attribute("prefix");
                if (prefix.startsWith('/')) prefix.remove(0, 1);
                if (!prefix.isEmpty() && !prefix.endsWith('/')) prefix += '/';

                const QDomNodeList files = resElem.elementsByTagName("file");
                for (int j = 0; j < files.count(); ++j) {
                    const QDomElement fileElem = files.at(j).toElement();
                    const QString alias = fileElem.attribute("alias");
                    const QString relPath = fileElem.text().trimmed();
                    const QString virtualName = prefix + (alias.isEmpty() ? relPath : alias);

                    if (virtualName == target)
                        return QDir(qrcDir).absoluteFilePath(relPath);
                }
            }
        }
        return {};
    }

    QString loadAndFixCss(const QString &diskCssPath, const QString &projectDir)
    {
        QFile f(diskCssPath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            settings().statusValue.setText(QString("Could not open stylesheet: %1").arg(diskCssPath));
            return {};
        }

        QString css = QString::fromUtf8(f.readAll());
        // Substituting url(:/icons/pic.png) with real file system paths
        static const QRegularExpression urlRx("url\\(\\s*['\"]?(:/[^'\")\\s]+)['\"]?\\s*\\)");
        auto it = urlRx.globalMatch(css);
        while (it.hasNext()) {
            const auto match = it.next();
            const QString resolved = resolveQrcPath(match.captured(1), projectDir);
            if (!resolved.isEmpty()) {
                css.replace(match.captured(0), QString("url(\"%1\")").arg(resolved));
            }
        }
        settings().statusValue.setText(QString("Successfully resolved stylesheet(s) (%1): <i>%2</i>").arg(m_source, m_resolved_stylesheets.join(", ")));
        return css;
    }

    QString resolveActiveStylesheet()
    {
        m_resolved_stylesheets.clear();
        const QString projectDir = Utils::globalMacroExpander()->expand(QString("%{ActiveProject:Path}"));

        // Mode 2: CSS-file path specified manually
        if (settings().setStylesheetManually()) {
            const QString stylesheetPath = settings().stylesheetPath().toFSPathString();
            m_source = "manually specified";
            return loadAndFixCss(stylesheetPath, projectDir);
        } else {
            m_source = "from source";
        }

        // Mode 1: Parsing main.cpp
        QString mainCppPath = settings().mainCppPath().toFSPathString();

        QFile mainFile(mainCppPath);
        if (!mainFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            settings().statusValue.setText(QString("Could not open main.cpp: '%1'").arg(mainCppPath));
            return {};
        }
        const QString code = QString::fromUtf8(mainFile.readAll());
        // Searching for string literals like ":/.../style.css" or "path/to/style.qss"
        static const QRegularExpression cssLiteralRx("[\"']([^\"']+\\.(?:css|qss))[\"']");
        QString combinedCss;
        auto it = cssLiteralRx.globalMatch(code);
        while (it.hasNext()) {
            const QString rawPath = it.next().captured(1);
            const QString diskPath = rawPath.startsWith(":/")
                                         ? resolveQrcPath(rawPath, projectDir)
                                         : QFileInfo(mainCppPath).absoluteDir().absoluteFilePath(rawPath);
            m_resolved_stylesheets.append(QFileInfo(diskPath).fileName());
            combinedCss += loadAndFixCss(diskPath, projectDir) + "\n";
        }
        return combinedCss;
    }


    ShutdownFlag aboutToShutdown() final
    {
        // Save settings
        // Disconnect from signals that are not needed during shutdown
        // Hide UI (if you add UI that is not in the main window directly)
        return SynchronousShutdown;
    }

private:
    void triggerAction()
    {
        if (!settings().disablePlugin.value()) {
            onCurrentEditorChanged(Core::EditorManager::currentEditor());
        }
        else {
            QTimer::singleShot(100, [this]() {
                const QString myStyle = resolveActiveStylesheet();
                QWidget *container = getFormEditorContainer();
                if (container) container->setStyleSheet("");
            });
        }
    }
};

} // namespace FormStylePreview::Internal

#include <formstylepreview.moc>
