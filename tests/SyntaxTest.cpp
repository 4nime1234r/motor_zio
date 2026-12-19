#include <iostream>
#include <memory>
#include <string>

#include "zio/ui/Syntax.h"
#include "zio/ui/UI.h"

using namespace zio::ui;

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

bool has(const std::vector<TextSpan>& spans, std::size_t from, std::size_t to, Color color)
{
    for (const TextSpan& span : spans)
        if (span.from == from && span.to == to && span.color.r == color.r && span.color.g == color.g && span.color.b == color.b)
            return true;
    return false;
}

KeyEvent key(zio::events::KeyCode code, bool ctrl = false, bool shift = false)
{
    KeyEvent event;
    event.code            = code;
    event.modifiers.ctrl  = ctrl;
    event.modifiers.shift = shift;
    return event;
}

}

int main()
{
    using zio::events::KeyCode;
    const SyntaxColors colors;

    const auto lines = highlightCode("int a = 42; // nota\n/* uno\n dos */ return \"x\\\"y\";\n#include <a>", CodeLanguage::Cpp);
    check(lines.size() == 4, "una lista por linea");
    check(has(lines[0], 0, 3, colors.type), "tipo");
    check(has(lines[0], 8, 10, colors.number), "numero");
    check(has(lines[0], 12, 19, colors.comment), "comentario de linea");
    check(has(lines[1], 0, 6, colors.comment), "comentario de bloque");
    check(has(lines[2], 0, 7, colors.comment), "fin de bloque");
    check(has(lines[2], 8, 14, colors.keyword), "palabra clave");
    check(has(lines[2], 15, 21, colors.string), "cadena con comillas escapadas");
    check(has(lines[3], 0, 8, colors.preproc), "preprocesador");

    const auto error = parseDiagnostic("C:\\p\\assets\\scripts\\Girar.cpp(12,5): error C2065: 'x': no declarado [C:\\p\\a.vcxproj]");
    check(error && error->file == "C:\\p\\assets\\scripts\\Girar.cpp" && error->line == 12 && error->column == 5 && error->error,
          "diagnostico");
    check(error && error->message == "C2065: 'x': no declarado", "mensaje");
    const auto warning = parseDiagnostic("assets/scripts/Girar.cs(3,1): warning CS0168: sin usar");
    check(warning && !warning->error && warning->line == 3, "aviso");
    check(!parseDiagnostic("Compilando (2): todo bien"), "linea normal");

    TextEdit edit;
    edit.setCodeMode(true);
    edit.setText("void f()\n{");
    edit.goTo(2, 2);
    edit.onKeyDown(key(KeyCode::Enter));
    check(edit.text() == "void f()\n{\n    ", "sangria tras llave");
    edit.onChar(U'a');
    edit.onChar(U'b');
    check(edit.text() == "void f()\n{\n    ab", "escribir");
    edit.undo();
    check(edit.text() == "void f()\n{\n    ", "deshacer lo escrito de una vez");
    edit.undo();
    check(edit.text() == "void f()\n{", "deshacer el salto");
    edit.redo();
    check(edit.text() == "void f()\n{\n    ", "rehacer");
    edit.setText("a\nb\nc");
    edit.selectAll();
    edit.onKeyDown(key(KeyCode::Tab));
    check(edit.text() == "    a\n    b\n    c", "sangrar la seleccion");
    edit.onKeyDown(key(KeyCode::Tab, false, true));
    check(edit.text() == "a\nb\nc", "quitar sangria");
    edit.goTo(3, 1);
    check(edit.caretLine() == 2 && edit.caretColumn() == 1, "ir a una linea");

    return failures == 0 ? 0 : 1;
}
