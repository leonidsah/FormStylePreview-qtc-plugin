#pragma once

#include <coreplugin/dialogs/ioptionspage.h>
#include <qlabel.h>

namespace FormStylePreview::Internal {
using namespace Utils;

class PluginOptionsPage final : public Core::IOptionsPage
{
public:
    PluginOptionsPage();
};

class PluginSettings final : public AspectContainer
{
public:
    PluginSettings();
    ~PluginSettings() = default;

    SelectionAspect setStylesheetManually;
    FilePathAspect mainCppPath;
    FilePathAspect stylesheetPath;
    BoolAspect disablePlugin;
    QLabel statusLabel{"Last apply status:"}, statusValue;
    QLabel hintLabel1{"Hint: Use <i>Ctrl+Alt+Meta+A</i> or close & reopen current form editor to reapply stylesheet."};
    QLabel hintLabel2
        {"<b>Note:</b> While plugin is enabled, widget's 'stylesheet' property temporarily appears changed in 'Property editor' view.\n"
         "These changes do not persist in target .ui file, though changing it while plugin is enabled is untested."};


private:
    void setup(BaseAspect *aspect, const QVariant &value,
               const Key &settingsKey,
               const Key &shortName,
               const QString &label);

    QHash<Key, BaseAspect *> m_nameToAspect;
    QHash<BaseAspect *, Key> m_aspectToName;
};

PluginSettings &settings();

} // namespace FormStylePreview::Internal
