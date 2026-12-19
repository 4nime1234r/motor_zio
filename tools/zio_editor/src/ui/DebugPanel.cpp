#include "ui/DebugPanel.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>

#include "debug/Netcoredbg.h"
#include "zio/jobs/JobSystem.h"
#include "zio/scripting/DotNet.h"
#include "zio/scripting/Language.h"
#include "zio/scripting/Lua.h"
#include "zio/scripting/NativeScripts.h"
#include "zio/ui/Translate.h"

namespace fs = std::filesystem;

namespace zio_editor
{

namespace
{

std::string shown(const fs::path& path)
{
    const std::u8string name = path.filename().u8string();
    return std::string(name.begin(), name.end());
}

fs::path editorExecutable()
{
    wchar_t buffer[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH * 4);
    return fs::path(std::wstring(buffer, length));
}

zio::scripting::ScriptLanguage* language(const char* id)
{
    for (const auto& item : zio::scripting::Languages::instance().all())
        if (item->id() == id)
            return item.get();
    return nullptr;
}

bool usesLanguage(const fs::path& root, const char* id)
{
    const auto* item = language(id);
    return item && item->hasSources(root);
}

bool hasBreakpoint(const std::vector<Breakpoint>& points, std::initializer_list<const char*> extensions)
{
    return std::any_of(points.begin(), points.end(), [&](const Breakpoint& point) {
        const std::string extension = point.file.extension().string();
        return std::any_of(extensions.begin(), extensions.end(), [&](const char* each) { return extension == each; });
    });
}

}

std::unique_ptr<zio::ui::Widget> DebugPanel::build()
{
    using namespace zio::ui;
    auto page = std::make_unique<VBox>();
    page->setSeparation(4.f);

    auto* bar = page->add<HBox>();
    const auto button = [bar](const char* text, const char* tip, std::function<void()> action) {
        Button* item = bar->add<Button>(text);
        item->setTooltip(tip);
        item->setOnClick(std::move(action));
        return item;
    };
    start_    = button("Depurar", "F6", [this]() { start(); });
    continue_ = button("Continuar", "F6", [this]() { command(DebugCommand::Continue); });
    stepOver_ = button("Paso a paso", "F10", [this]() { command(DebugCommand::StepOver); });
    stepInto_ = button("Entrar", "F11", [this]() { command(DebugCommand::StepInto); });
    stepOut_  = button("Salir de la función", "Shift+F11", [this]() { command(DebugCommand::StepOut); });
    stop_     = button("Detener", "Shift+F6", [this]() { stop(); });
    status_   = bar->add<Label>(std::string("Pon un punto de interrupción con clic en el margen o con F9."));

    auto* columns = page->add<HBox>();
    columns->setExpand(true, true);
    columns->setSeparation(12.f);
    const auto column = [columns](const char* title) {
        auto* box = columns->add<VBox>();
        box->setExpand(true, true);
        box->add<Label>(std::string(tr(title)))->setBold(true);
        auto* scroll = box->add<ScrollContainer>();
        scroll->setExpand(true, true);
        auto* list = scroll->add<VBox>();
        list->setSeparation(2.f);
        return list;
    };
    stack_     = column("Pila de llamadas");
    variables_ = column("Variables");
    updateButtons();
    return page;
}

void DebugPanel::updateButtons()
{
    if (!start_)
        return;
    start_->setEnabled(!active());
    continue_->setEnabled(paused_);
    stepOver_->setEnabled(paused_);
    stepInto_->setEnabled(paused_);
    stepOut_->setEnabled(paused_);
    stop_->setEnabled(active());
}

void DebugPanel::start()
{
    if (active())
        return;
    EditorContext& context = services_.context();
    if (!context.project().isOpen() || context.playing())
        return;
    if (!code_.saveAll())
        return;

    const fs::path root = context.project().rootDir();
    const bool native   = usesLanguage(root, "cpp");
    const bool managed  = usesLanguage(root, "csharp");
    const bool lua      = usesLanguage(root, "lua");
    if (!native && !managed && !lua)
    {
        services_.log("El proyecto no tiene scripts que depurar.", true);
        return;
    }
    const std::vector<Breakpoint> points = code_.breakpoints();
    const bool nativePoints              = native && hasBreakpoint(points, {".cpp", ".cc", ".h", ".hpp"});
    const bool managedPoints             = managed && hasBreakpoint(points, {".cs"});
    const bool luaPoints                 = lua && hasBreakpoint(points, {".lua"});
    const Target target                  = managedPoints ? Target::Managed
                                           : nativePoints ? Target::Native
                                           : luaPoints    ? Target::Lua
                                           : native       ? Target::Native
                                           : managed      ? Target::Managed
                                                          : Target::Lua;
    if (nativePoints + managedPoints + luaPoints > 1)
        services_.log("Cada sesión depura un solo lenguaje: los puntos de los demás no se usarán en esta.", true);

    if (target == Target::Managed && !fs::exists(netcoredbgPath()))
    {
        offerDebugger();
        return;
    }
    prepare(target);
}

void DebugPanel::offerDebugger()
{
    using namespace zio::ui;
    auto dialog  = std::make_unique<Dialog>("Falta una herramienta");
    auto content = std::make_unique<VBox>();
    content->add<Label>(std::string("Para depurar scripts de C# hace falta netcoredbg (de Samsung, licencia MIT)."));
    content->add<Label>(std::string("Se descarga de sus publicaciones en GitHub y se guarda junto a los datos del editor."));
    dialog->setContent(std::move(content));
    dialog->setWidth(560.f);
    Dialog* raw = dialog.get();
    dialog->addButton("Ahora no", [raw]() { raw->cancel(); });
    dialog->addButton(
        "Instalar",
        [this, raw]() {
            raw->close();
            preparing_ = true;
            cancelled_ = false;
            buildError_.clear();
            updateButtons();
            status_->setText("Descargando netcoredbg...");
            zio::jobs::JobSystem::instance().enqueue([this]() { buildOk_ = installNetcoredbg(&buildError_); },
                                                     [this]() {
                                                         preparing_ = false;
                                                         updateButtons();
                                                         status_->setText("");
                                                         if (!buildOk_)
                                                             services_.log(buildError_, true);
                                                         else if (!cancelled_)
                                                             start();
                                                     });
        },
        true);
    services_.ui().openPopup(std::move(dialog));
}

void DebugPanel::prepare(Target target)
{
    EditorContext& context = services_.context();
    const fs::path root    = context.project().rootDir();
    std::error_code ec;
    fs::create_directories(root / ".zio", ec);
    sceneCopy_ = root / ".zio" / "depurar.zscene3d";
    std::string error;
    if (!context.writeSceneCopy(sceneCopy_, &error))
    {
        services_.log("No se pudo preparar la escena para depurar: " + error, true);
        return;
    }

    const bool native = usesLanguage(root, "cpp");
    const bool sharp  = usesLanguage(root, "csharp");
    if (!native)
        fs::remove(zio::scripting::NativeScripts::debugDllPath(root), ec);
    if (!sharp)
        fs::remove(root / ".zio" / "csharp-debug" / "Scripts.dll", ec);
    const bool lua = usesLanguage(root, "lua");
    for (const char* id : {"cpp", "csharp"})
    {
        if (!usesLanguage(root, id))
            continue;
        std::string problem;
        if (!language(id)->toolsAvailable(&problem))
        {
            services_.log(problem, true);
            return;
        }
        language(id)->prepareProject(root);
    }

    preparing_ = true;
    cancelled_ = false;
    buildError_.clear();
    updateButtons();
    status_->setText("Compilando para depurar...");
    zio::jobs::JobSystem::instance().enqueue(
        [this, root, native, sharp, lua]() {
            const auto line = [this](const std::string& text) {
                if (text.find(" error ") == std::string::npos)
                    return;
                std::lock_guard<std::mutex> lock(linesMutex_);
                buildLines_.push_back(text);
            };
            buildOk_ = (!native || zio::scripting::NativeScripts::buildScripts(root, line, &buildError_, {}, nullptr, true)) &&
                       (!sharp || zio::scripting::DotNetRuntime::buildScripts(root, line, &buildError_, true)) &&
                       (!lua || zio::scripting::LuaRuntime::buildScripts(root, line, &buildError_));
        },
        [this, target]() {
            preparing_ = false;
            refresh();
            if (cancelled_ || !buildOk_)
            {
                if (!cancelled_)
                    services_.log(buildError_, true);
                status_->setText("");
                updateButtons();
                return;
            }
            launch(target);
        });
}

void DebugPanel::launch(Target target)
{
    DebugLaunch setup;
    setup.executable  = editorExecutable();
    setup.projectRoot = services_.context().project().rootDir();
    setup.scene       = sceneCopy_;
    setup.netcoredbg  = netcoredbgPath();
    setup.breakpoints = code_.breakpoints();
    debugger_         = target == Target::Managed ? createManagedDebugger()
                        : target == Target::Lua   ? createLuaDebugger()
                                                  : createNativeDebugger();
    code_.setOnBreakpointsChanged([this]() {
        if (debugger_)
            debugger_->setBreakpoints(code_.breakpoints());
    });
    std::string error;
    if (!debugger_->start(setup, &error))
    {
        services_.log(error, true);
        finish();
        return;
    }
    const std::string name = target == Target::Managed ? "C#" : target == Target::Lua ? "Lua" : "C++";
    status_->setText("Depurando " + name);
    services_.log("Depurando los scripts de " + name + ".");
    updateButtons();
}

void DebugPanel::command(DebugCommand command)
{
    if (!debugger_ || !paused_)
        return;
    paused_ = false;
    code_.setExecutionLine({}, 0);
    updateButtons();
    debugger_->command(command);
}

void DebugPanel::stop()
{
    cancelled_ = true;
    if (debugger_)
        finish();
}

void DebugPanel::finish()
{
    if (debugger_)
        debugger_->stop();
    debugger_.reset();
    paused_ = false;
    code_.setExecutionLine({}, 0);
    showStack({}, {});
    status_->setText("");
    updateButtons();
}

void DebugPanel::refresh()
{
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> lock(linesMutex_);
        lines.swap(buildLines_);
    }
    for (const std::string& line : lines)
        services_.log(line, true);
    if (!debugger_)
        return;
    for (const DebugEvent& event : debugger_->poll())
    {
        handle(event);
        if (!debugger_)
            return;
    }
}

void DebugPanel::handle(const DebugEvent& event)
{
    switch (event.kind)
    {
    case DebugEvent::Kind::Output:
        services_.log(event.text, event.text.rfind("[error]", 0) == 0);
        break;
    case DebugEvent::Kind::Running:
        paused_ = false;
        updateButtons();
        break;
    case DebugEvent::Kind::Stopped:
        paused_ = true;
        showStack(event.frames, event.variables);
        updateButtons();
        if (!event.frames.empty())
        {
            const DebugFrame& top = event.frames.front();
            status_->setText(shown(top.file) + ":" + std::to_string(top.line));
            if (onShowLine_)
                onShowLine_(top.file, top.line);
            code_.setExecutionLine(top.file, top.line);
        }
        break;
    case DebugEvent::Kind::Exited:
        services_.log(event.text);
        finish();
        break;
    }
}

void DebugPanel::showStack(const std::vector<DebugFrame>& frames, const std::vector<DebugVariable>& variables)
{
    if (!stack_)
        return;
    services_.ui().setFocus(nullptr);
    stack_->clearChildren();
    variables_->clearChildren();
    for (const DebugFrame& frame : frames)
    {
        auto* item = stack_->add<zio::ui::Button>(frame.function + "  —  " + shown(frame.file) + ":" + std::to_string(frame.line));
        item->setOnClick([this, file = frame.file, line = frame.line]() {
            if (onShowLine_)
                onShowLine_(file, line);
        });
    }
    for (const DebugVariable& variable : variables)
        variables_->add<zio::ui::Label>(std::string(static_cast<std::size_t>(variable.depth) * 4, ' ') + variable.name + " = " +
                                        variable.value);
}

}
