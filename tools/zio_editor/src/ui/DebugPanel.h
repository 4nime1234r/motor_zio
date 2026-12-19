#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "debug/Debugger.h"
#include "ui/CodePanel.h"
#include "ui/Panels.h"

namespace zio_editor
{

class DebugPanel
{
public:
    DebugPanel(EditorServices& services, CodePanel& code) : services_(services), code_(code) {}

    std::unique_ptr<zio::ui::Widget> build();
    void refresh();

    bool active() const { return debugger_ != nullptr || preparing_; }
    bool paused() const { return paused_; }
    void setOnShowLine(std::function<void(const std::filesystem::path&, std::size_t)> callback) { onShowLine_ = std::move(callback); }

    void start();
    void command(DebugCommand command);
    void stop();

private:
    enum class Target
    {
        Native,
        Managed,
        Lua
    };

    void prepare(Target target);
    void launch(Target target);
    void offerDebugger();
    void handle(const DebugEvent& event);
    void showStack(const std::vector<DebugFrame>& frames, const std::vector<DebugVariable>& variables);
    void finish();
    void updateButtons();

    EditorServices& services_;
    CodePanel& code_;
    std::unique_ptr<Debugger> debugger_;
    std::function<void(const std::filesystem::path&, std::size_t)> onShowLine_;
    std::filesystem::path sceneCopy_;
    std::atomic<bool> preparing_{false};
    bool cancelled_ = false;
    bool paused_    = false;
    std::mutex linesMutex_;
    std::vector<std::string> buildLines_;
    std::string buildError_;
    bool buildOk_ = false;

    zio::ui::Button* start_     = nullptr;
    zio::ui::Button* continue_  = nullptr;
    zio::ui::Button* stepOver_  = nullptr;
    zio::ui::Button* stepInto_  = nullptr;
    zio::ui::Button* stepOut_   = nullptr;
    zio::ui::Button* stop_      = nullptr;
    zio::ui::Label* status_     = nullptr;
    zio::ui::VBox* stack_       = nullptr;
    zio::ui::VBox* variables_   = nullptr;
};

}
