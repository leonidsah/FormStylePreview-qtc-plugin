#include "pluginoptionspage.h"

#include <coreplugin/icore.h>
#include <utils/layoutbuilder.h>
#include <utils/pathchooser.h>
#include <utils/macroexpander.h>
#include <QLabel>

namespace FormStylePreview::Internal {

PluginSettings &settings()
{
    static PluginSettings theSettings;
    return theSettings;
}

PluginSettings::PluginSettings()
{
    setAutoApply(false);

    FilePath defaultMainPath;
    const FilePath activeProjDir = Utils::FilePath::fromString(
        globalMacroExpander()->expand(QString("%{ActiveProject:Path}")));
    if (!activeProjDir.isEmpty() && activeProjDir.pathAppended("main.cpp").exists())
        defaultMainPath = activeProjDir.pathAppended("main.cpp");

    setup(&setStylesheetManually, false, "SetStylesheetManually", {}, "");
    setup(&mainCppPath, {}, "MainCppPath", {}, "Source file");
    setup(&stylesheetPath, {}, "GlobalCssPath", {}, "Stylesheet");
    setup(&disablePlugin, false, "DisablePlugin", {}, "Disable form style preview");

    setStylesheetManually.addOption("Find stylesheet references in source file (e.g., main.cpp)");
    setStylesheetManually.addOption("Use specified stylesheet");
    setStylesheetManually.addOnVolatileValueChanged(this, [this] {
        bool selectedOption = setStylesheetManually.volatileValue() == 0;
        stylesheetPath.setEnabled(!selectedOption);
        mainCppPath.setEnabled(selectedOption);

    });
    mainCppPath.setExpectedKind(PathChooserKind::File);
    mainCppPath.setPromptDialogFilter("All files (*)");
    mainCppPath.setDefaultPathValue(defaultMainPath);
    stylesheetPath.setExpectedKind(PathChooserKind::File);
    stylesheetPath.setPromptDialogFilter("Stylesheets (*.css *.qss)");

    setLayouter([this] {
        using namespace Layouting;
        return Column { spacing(10), Row {disablePlugin, st}, Row {
            Column {
                setStylesheetManually,
                st
            },
            Column {
                Row { mainCppPath },
                Row { stylesheetPath },
                st
            }
        }, Row {statusLabel, statusValue, st}, hr, hintLabel1, hintLabel2, st};
    });
    readSettings();
    bool savedOption = setStylesheetManually.value() == 0;
    stylesheetPath.setEnabled(!savedOption);
    mainCppPath.setEnabled(savedOption);

    auto *s = Core::ICore::settings();
    statusValue.setText("No form editors have been opened");
    statusValue.setTextInteractionFlags(Qt::TextSelectableByMouse);
}

void PluginSettings::setup(BaseAspect *aspect,
                           const QVariant &value,
                           const Key &settingsKey,
                           const Key &shortName,
                           const QString &labelText)
{
    aspect->setSettingsKey("FormStylePreview", settingsKey);
    aspect->setDefaultVariantValue(value);
    aspect->setLabelText(labelText);
    aspect->setAutoApply(false);
    registerAspect(aspect);
}

PluginOptionsPage::PluginOptionsPage()
{
    Core::IOptionsPage::registerCategory("FormStylePreview",
                                         "Form Style Preview",
                                         Utils::FilePath(":/icon.png"));
    setId("FormStylePreview.Settings");
    setDisplayName("General");
    setCategory("FormStylePreview");
    //setWidgetCreator([] { return new PluginOptionsWidget; });
    setSettingsProvider([] { return &settings(); });
}

} // namespace FormStylePreview::Internal
