#include "ui/Accessibility.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace zio_editor
{

AccessibilityOptions readAccessibility(const fs::path& file)
{
    AccessibilityOptions options;
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string key   = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        if (key == "idioma")
            options.language = value == "en" ? "en" : "es";
        else if (key == "contraste")
            options.highContrast = value == "1";
        else if (key == "narrador")
            options.narrator = value == "1";
        else if (key == "texto")
            options.textPercent = std::clamp(std::atoi(value.c_str()), 75, 200);
    }
    return options;
}

bool writeAccessibility(const fs::path& file, const AccessibilityOptions& options)
{
    if (file.empty())
        return false;
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << "idioma=" << options.language << "\ncontraste=" << (options.highContrast ? 1 : 0)
        << "\nnarrador=" << (options.narrator ? 1 : 0) << "\ntexto=" << options.textPercent << "\n";
    return static_cast<bool>(out);
}

std::map<std::string, std::string> translationsFor(const std::string& language)
{
    if (language != "en")
        return {};
    return {
        {"Proyecto", "Project"},
        {"Escena", "Scene"},
        {"Ver", "View"},
        {"Ayuda", "Help"},
        {"Objeto", "Object"},
        {"Archivo", "File"},
        {"Sistema de archivos", "File system"},
        {"Inspector", "Inspector"},
        {"Salida", "Output"},
        {"Rendimiento", "Performance"},
        {"Código", "Code"},
        {"Lista de proyectos", "Project list"},
        {"Plantillas", "Templates"},
        {"Aprender", "Learn"},
        {"Buscar en una carpeta", "Scan a folder"},
        {"Orden: recientes", "Sort: recent"},
        {"Orden: nombre", "Sort: name"},
        {"Empieza un proyecto desde una plantilla", "Start a project from a template"},
        {"Un proyecto en blanco, sin escena ni scripts.", "An empty project, with no scene or scripts."},
        {"Una escena con suelo, cubo, cámara y luz, lista para jugar.", "A scene with floor, cube, camera and light, ready to play."},
        {"La escena básica con un script de C# que hace girar el cubo.", "The basic scene with a C# script that spins the cube."},
        {"La escena básica con un script de C++ que hace girar el cubo.", "The basic scene with a C++ script that spins the cube."},
        {"Documentación", "Documentation"},
        {"Guía del motor", "Engine guide"},
        {"Referencia de la API", "API reference"},
        {"Formato de los paquetes", "Package format"},
        {"Ejemplos", "Examples"},
        {"Novedades y descargas", "Releases and downloads"},
        {"Informar de un error", "Report a bug"},
        {"Atajos del editor", "Editor shortcuts"},
        {"Jugar o detener", "Play or stop"},
        {"Punto de interrupción", "Breakpoint"},
        {"Entrar en la función", "Step into"},
        {"Duplicar el nodo", "Duplicate node"},
        {"Eliminar el nodo", "Delete node"},
        {"Mover, rotar y escalar", "Move, rotate and scale"},
        {"Centrar la selección", "Focus selection"},
        {"Copiar y pegar", "Copy and paste"},
        {"Quitar la selección", "Clear selection"},
        {"Abrir en el editor de código", "Open in code editor"},
        {"Autor", "Author"},
        {"Versión", "Version"},
        {"Descripción", "Description"},
        {"Modificado", "Modified"},
        {"Escenas", "Scenes"},
        {"Scripts de C++", "C++ scripts"},
        {"Scripts de C#", "C# scripts"},
        {"Scripts de Lua", "Lua scripts"},
        {"listo", "ready"},
        {"falta instalar", "not installed"},
        {"Buscar proyectos en una carpeta", "Scan a folder for projects"},
        {"Proyectos encontrados", "Projects found"},
        {"No se pudo duplicar el proyecto.", "The project could not be duplicated."},
        {"Proyecto duplicado", "Project duplicated"},
        {"Proyectos", "Projects"},
        {"Volver al editor", "Back to the editor"},
        {"Filtrar proyectos", "Filter projects"},
        {"Editar", "Edit"},
        {"Abrir carpeta", "Open folder"},
        {"Quitar de la lista", "Remove from list"},
        {"Todavía no hay proyectos. Crea uno o abre una carpeta.", "No projects yet. Create one or open a folder."},
        {"Ningún proyecto coincide con el filtro.", "No project matches the filter."},
        {"Nuevo proyecto...", "New project..."},
        {"Nuevo proyecto", "New project"},
        {"Abrir proyecto...", "Open project..."},
        {"Abrir proyecto", "Open project"},
        {"Proyectos recientes", "Recent projects"},
        {"Compilar scripts", "Build scripts"},
        {"Abrir proyecto en el editor de código", "Open project in code editor"},
        {"Elegir editor de código...", "Choose code editor..."},
        {"Editor de código", "Code editor"},
        {"Información del juego...", "Game information..."},
        {"Información del juego", "Game information"},
        {"Exportar juego...", "Export game..."},
        {"Exportar juego", "Export game"},
        {"Importar juego...", "Import game..."},
        {"Importar juego", "Import game"},
        {"Jugar un juego exportado...", "Play an exported game..."},
        {"Jugar un juego exportado", "Play an exported game"},
        {"Guardar", "Save"},
        {"Guardar como...", "Save as..."},
        {"Guardar escena como", "Save scene as"},
        {"Posición de los paneles", "Panel position"},
        {"Restablecer disposición", "Reset layout"},
        {"Izquierda", "Left"},
        {"Derecha", "Right"},
        {"Abajo", "Bottom"},
        {"Buscar actualizaciones...", "Check for updates..."},
        {"Buscar actualizaciones", "Check for updates"},
        {"Novedades de la actualización...", "What is new in the update..."},
        {"Novedades", "What is new"},
        {"Deshacer", "Undo"},
        {"Rehacer", "Redo"},
        {"Copiar", "Copy"},
        {"Pegar", "Paste"},
        {"Duplicar", "Duplicate"},
        {"Eliminar", "Delete"},
        {"Eliminar...", "Delete..."},
        {"Eliminar archivo", "Delete file"},
        {"Quitar", "Remove"},
        {"Añadir objeto", "Add object"},
        {"Añadir script", "Add script"},
        {"Nodo vacío", "Empty node"},
        {"Cubo", "Cube"},
        {"Luz puntual", "Point light"},
        {"Luz focal", "Spot light"},
        {"Malla (.obj, .gltf, .glb)", "Mesh (.obj, .gltf, .glb)"},
        {"Prefab (escena reutilizable)", "Prefab (reusable scene)"},
        {"Jugar", "Play"},
        {"Detener", "Stop"},
        {"Cancelar", "Cancel"},
        {"Aceptar", "OK"},
        {"Crear", "Create"},
        {"Crear...", "Create..."},
        {"Crear archivo", "Create file"},
        {"Abrir", "Open"},
        {"Cerrar", "Close"},
        {"Salir", "Quit"},
        {"Importar", "Import"},
        {"Exportar", "Export"},
        {"Descartar", "Discard"},
        {"Descargar", "Download"},
        {"Más tarde", "Later"},
        {"Ahora no", "Not now"},
        {"Instalar", "Install"},
        {"Reiniciar y actualizar", "Restart and update"},
        {"Limpiar", "Clear"},
        {"Examinar...", "Browse..."},
        {"Carpeta padre", "Parent folder"},
        {"Nombre", "Name"},
        {"Plantilla", "Template"},
        {"Vacío", "Empty"},
        {"Escena básica", "Basic scene"},
        {"Escena con script de C#", "Scene with a C# script"},
        {"Escena con script de C++", "Scene with a C++ script"},
        {"Filtrar archivos", "Filter files"},
        {"Filtrar nodos", "Filter nodes"},
        {"Color", "Color"},
        {"Emisivo", "Emissive"},
        {"Escala UV", "UV scale"},
        {"Doble cara", "Double sided"},
        {"Proyecta sombra", "Casts shadow"},
        {"Transparencia: mezcla", "Transparency: blend"},
        {"Transparencia: opaco", "Transparency: opaque"},
        {"Bucle", "Loop"},
        {"Reproducir", "Play"},
        {"Velocidad", "Speed"},
        {"(sin animaciones)", "(no animations)"},
        {"(sin archivo)", "(no file)"},
        {"Tipo: Focal", "Type: Spot"},
        {"Tipo: Puntual", "Type: Point"},
        {"Panorama (imagen)", "Panorama (image)"},
        {"Restablecer al material del modelo", "Reset to the model material"},
        {"Selecciona un nodo en la Jerarquía.", "Select a node in the hierarchy."},
        {"Abre o crea un proyecto desde el menú Proyecto.", "Open or create a project from the Project menu."},
        {"Abre un script desde el panel Sistema de archivos.", "Open a script from the File system panel."},
        {"Cambios sin guardar", "Unsaved changes"},
        {"Código sin guardar", "Unsaved code"},
        {"Hay scripts con cambios sin guardar.", "Some scripts have unsaved changes."},
        {"Falta una herramienta", "A tool is missing"},
        {"Faltan datos del juego", "Game data is missing"},
        {"Falta la escena inicial", "The starting scene is missing"},
        {"Carpeta de salida", "Output folder"},
        {"Nombre del archivo del juego", "Game file name"},
        {"Protección", "Protection"},
        {"Contraseña (recomendado)", "Password (recommended)"},
        {"Archivo de clave aparte", "Separate key file"},
        {"Sin contraseña (solo ofusca, no protege)", "No password (obfuscates only)"},
        {"Contraseña (mínimo 8 caracteres)", "Password (at least 8 characters)"},
        {"Repite la contraseña", "Repeat the password"},
        {"Contraseña", "Password"},
        {"Contraseña (si la tiene)", "Password (if it has one)"},
        {"Archivo de clave (.zkey, si lo tiene)", "Key file (.zkey, if it has one)"},
        {"Archivo del juego (.zgame)", "Game file (.zgame)"},
        {"Firmar con mi clave de autor (demuestra que el juego es tuyo)", "Sign with my author key (proves the game is yours)"},
        {"Incluir el código fuente de los scripts", "Include the script source code"},
        {"Solo los cambios desde la última exportación completa", "Only the changes since the last full export"},
        {"Dividir en partes de este tamaño en MB (vacío para no dividir)", "Split into parts of this size in MB (empty for one file)"},
        {"Permitir abrir este juego en el editor (importar)", "Allow opening this game in the editor (import)"},
        {"Confiar en este autor", "Trust this author"},
        {"Sin firma del autor", "Not signed by the author"},
        {"Juego protegido", "Protected game"},
        {"Este juego está cifrado. Escribe la contraseña para jugar.", "This game is encrypted. Type the password to play."},
        {"La firma no es la de siempre", "The signature has changed"},
        {"Jugar de todos modos", "Play anyway"},
        {"Ojo: confías en un autor con este nombre, pero con otra clave.", "Warning: you trust an author with this name, but with a different key."},
        {"Nombre (en assets/scenes)", "Name (in assets/scenes)"},
        {"Las contraseñas no coinciden.", "The passwords do not match."},
        {"La contraseña debe tener al menos 8 caracteres.", "The password needs at least 8 characters."},
        {"Idioma", "Language"},
        {"Accesibilidad", "Accessibility"},
        {"Alto contraste", "High contrast"},
        {"Narrador", "Screen reader voice"},
        {"Tamaño del texto", "Text size"},
        {"Depurar", "Debug"},
        {"Continuar", "Continue"},
        {"Paso a paso", "Step over"},
        {"Entrar", "Step into"},
        {"Salir de la función", "Step out"},
        {"Depurador", "Debugger"},
        {"Pila de llamadas", "Call stack"},
        {"Variables", "Variables"},
    };
}

void applyContrast(zio::ui::Theme& theme, bool high)
{
    zio::ui::Theme colors = zio::ui::makeZionTheme(theme.font);
    if (high)
    {
        using zio::ui::rgb;
        colors.page          = rgb(0x000000);
        colors.panel         = rgb(0x000000);
        colors.deep          = rgb(0x000000);
        colors.raised        = rgb(0x1a1a1a);
        colors.raisedHover   = rgb(0x333333);
        colors.raisedPressed = rgb(0x4d4d4d);
        colors.border        = rgb(0xffffff, 0.6f);
        colors.borderStrong  = rgb(0xffffff);
        colors.accent        = rgb(0xffd400);
        colors.accentHover   = rgb(0xffe666);
        colors.accentDim     = rgb(0xffd400, 0.5f);
        colors.textDim       = rgb(0xffffff);
        colors.danger        = rgb(0xff6666);
        colors.selection     = rgb(0x0066ff, 0.7f);
    }
    colors.font     = theme.font;
    colors.fontBold = theme.fontBold;
    theme           = colors;
}

}
