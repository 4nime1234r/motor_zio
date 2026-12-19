#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "ui/CodePanel.h"
#include "zio/ui/UI.h"

namespace fs = std::filesystem;
using namespace zio_editor;

namespace
{

int failures = 0;

void check(bool condition, const char* what)
{
    if (condition)
        return;
    std::cerr << "FALLO: " << what << "\n";
    ++failures;
}

class FakeServices final : public EditorServices
{
public:
    zio::ui::Context context_;
    EditorContext* editor = nullptr;

    EditorContext& context() override { return *editor; }
    zio::ui::Context& ui() override { return context_; }
    std::vector<zio::ui::MenuItem> addObjectItems() override { return {}; }
    std::vector<zio::ui::MenuItem> editItems() override { return {}; }
    void showPopup(std::vector<zio::ui::MenuItem>, zio::ui::Vec2) override {}
    float frameMs() const override { return 0.f; }
    void log(const std::string&, bool) override {}
    void openInCodeEditor(const fs::path&) override {}
    void scriptFileCreated(const std::string&) override {}
};

std::string read(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

zio::ui::TextEdit* visibleEditor(zio::ui::Widget& widget)
{
    if (auto* edit = dynamic_cast<zio::ui::TextEdit*>(&widget))
        return edit->visible() ? edit : nullptr;
    for (const auto& child : widget.children())
        if (auto* found = visibleEditor(*child))
            return found;
    return nullptr;
}

}

int main()
{
    const fs::path file = fs::current_path() / "Girar.cpp";
    std::ofstream(file, std::ios::binary | std::ios::trunc) << "\xEF\xBB\xBF" << "int a;\r\nint b;\r\n";

    FakeServices services;
    CodePanel panel(services);
    zio::ui::Widget* page = services.context_.root().addChild(panel.build());

    check(panel.open(file, 2, 1), "abrir");
    zio::ui::TextEdit* edit = visibleEditor(*page);
    check(edit != nullptr, "editor visible");
    if (!edit)
        return 1;
    check(edit->text() == "int a;\nint b;\n", "texto sin BOM ni CR");
    check(edit->caretLine() == 1, "salta a la linea");
    check(!panel.dirty(), "sin cambios");

    edit->onChar(U'x');
    check(panel.dirty(), "cambio detectado");
    check(panel.saveCurrent() && !panel.dirty(), "guardar");
    check(read(file) == "\xEF\xBB\xBF" "int a;\r\nxint b;\r\n", "conserva BOM y CRLF");

    panel.addDiagnostic({"Girar.cpp", 2, 1, true, "no vale"});
    panel.addDiagnostic({"Otro.cpp", 1, 1, true, "de otro"});
    check(edit->markers().size() == 1 && edit->markers().front().line == 2, "error en su linea");
    panel.clearDiagnostics();
    check(edit->markers().empty(), "limpiar errores");

    check(panel.open(file) && visibleEditor(*page) == edit, "no abre dos veces");
    check(!panel.open(fs::current_path() / "no_existe.cpp"), "archivo que no existe");

    int changes = 0;
    panel.setOnBreakpointsChanged([&changes]() { ++changes; });
    edit->goTo(2, 1);
    panel.toggleBreakpointAtCaret();
    check(panel.breakpoints().size() == 1 && panel.breakpoints().front().line == 2 && changes == 1, "poner punto");
    edit->goTo(1, 1);
    zio::ui::KeyEvent enter{};
    enter.code = zio::events::KeyCode::Enter;
    edit->onKeyDown(enter);
    check(panel.breakpoints().size() == 1 && panel.breakpoints().front().line == 3, "el punto sigue a su linea");
    edit->undo();
    check(panel.breakpoints().size() == 1 && panel.breakpoints().front().line == 2, "deshacer lo devuelve");
    panel.setExecutionLine(file, 2);
    check(edit->executionLine() == 2, "linea en ejecucion");
    panel.setExecutionLine({}, 0);
    edit->toggleBreakpoint(2);
    check(panel.breakpoints().empty() && edit->executionLine() == 0, "quitar punto");

    fs::remove(file);
    return failures == 0 ? 0 : 1;
}
