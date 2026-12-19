#include <iostream>
#include <string>

#include "zio/platform/Window.h"
#include "zio/ui/Bidi.h"
#include "zio/ui/Translate.h"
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

std::string utf8(std::initializer_list<char32_t> codes)
{
    std::string out;
    for (const char32_t code : codes)
        text::append(out, code);
    return out;
}

}

int main()
{
    check(text::visualOrder("hola (mundo)") == "hola (mundo)", "texto latino intacto");
    check(text::visualOrder(utf8({0x5D0, 0x5D1, 0x5D2})) == utf8({0x5D2, 0x5D1, 0x5D0}), "hebreo invertido");
    check(text::visualOrder(utf8({'a', ' ', 0x5D0, 0x5D1, ' ', 'b'})) == utf8({'a', ' ', 0x5D1, 0x5D0, ' ', 'b'}),
          "hebreo dentro de texto latino");
    check(text::visualOrder(utf8({0x5D0, ' ', '1', '2'})) == utf8({'1', '2', ' ', 0x5D0}), "numeros en orden");
    check(text::visualOrder(utf8({0x5D0, '(', 0x5D1, ')'})) == utf8({'(', 0x5D1, ')', 0x5D0}), "parentesis reflejados");
    check(text::visualOrder(utf8({0x628, 0x628, 0x628})) == utf8({0xFE90, 0xFE92, 0xFE91}), "arabe enlazado");
    check(text::visualOrder(utf8({0x644, 0x627})) == utf8({0xFEFB}), "ligadura lam alef");

    check(Button("Guardar").text() == "Guardar", "sin traduccion");
    setTranslations({{"Guardar", "Save"}});
    check(Button("Guardar").text() == "Save", "boton traducido");
    check(Label("Guardar").text() == "Save", "etiqueta traducida");
    check(MenuItem::item("Guardar").text == "Save", "menu traducido");
    check(tr("Otro") == "Otro", "texto sin entrada");
    check(Button("Guardar").accessibleText() == "Save", "texto para el narrador");
    setTranslations({});

    auto& window = zio::platform::Window::instance();
    const float before = window.dpiScale();
    window.setUiZoom(1.5f);
    check(window.dpiScale() == before * 1.5f, "tamano del texto");
    window.setUiZoom(1.f);

    return failures == 0 ? 0 : 1;
}
