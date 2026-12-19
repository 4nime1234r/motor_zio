import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEADERS = ROOT / "include" / "zio"

MODULES = {
    "core": ("Aplicación", "Bucle principal: hereda de `Application`, configura con `AppConfig` y llama a `run`."),
    "platform": ("Plataforma", "Ventana, modos de pantalla y selectores de archivos del sistema."),
    "input": ("Entrada", "Teclado, ratón y mandos."),
    "events": ("Eventos", "Bus para suscribirse a eventos de entrada y del motor."),
    "math": ("Matemáticas", "Vectores, matrices y cuaterniones."),
    "render": ("Dispositivo de dibujo", "Capa sobre Vulkan: búferes, texturas, pipelines y lectura de la imagen."),
    "renderer": ("Dibujo 2D", "Lotes de sprites, texturas, color y atlas."),
    "scene": ("Pila de escenas", "Cambiar, apilar y quitar escenas."),
    "scene2d": ("Escenas 2D", "Nodos, sprites, texto, mosaicos y partículas."),
    "scene3d": ("Escenas 3D", "Nodos, mallas, cámara, luces, animación y guardado."),
    "physics": ("Física 2D", "Cuerpos, formas, articulaciones y triggers."),
    "physics3d": ("Física 3D", "Cuerpos rígidos, formas, rayos y articulaciones."),
    "audio": ("Audio", "Clips, música en streaming, buses y sonido posicional."),
    "ui": ("Interfaz", "Widgets en árbol, diálogos, menús y paneles acoplables."),
    "scripting": ("Scripts", "Clase base de los scripts y compilación de C++ y C#."),
    "assets": ("Recursos", "Cargar, guardar y comparar imágenes."),
    "pack": ("Paquetes", "Cifrado, firma, partes, parches y autores de confianza."),
    "net": ("Red", "Cliente y servidor por TCP con mensajes."),
    "jobs": ("Tareas", "Trabajo en segundo plano con aviso al hilo principal."),
    "prefs": ("Preferencias", "Valores guardados en disco."),
}


def public_part(lines):
    out = []
    stack = []
    depth = 0
    pending = None
    for line in lines:
        text = line.strip()
        if not text or text.startswith("#") or text.startswith("namespace") or text.startswith("using namespace"):
            continue
        match = re.match(r"(?:template\s*<.*>\s*)?(class|struct|enum class|enum|union)\s+(?:ZIO_API\s+)?(\w+)", text)
        if match and not text.endswith(";"):
            pending = match.group(1)
        label = re.match(r"(public|private|protected)\s*:$", text)
        if label and stack:
            stack[-1][1] = label.group(1)
            continue
        hidden = any(entry[1] == "private" for entry in stack)
        opens = line.count("{")
        closes = line.count("}")
        if not hidden:
            out.append(line.replace("ZIO_API ", "").rstrip())
        for _ in range(opens):
            depth += 1
            if pending:
                stack.append([depth, "private" if pending == "class" else "public"])
                pending = None
        for _ in range(closes):
            if stack and stack[-1][0] == depth:
                was_hidden = any(entry[1] == "private" for entry in stack[:-1])
                private_end = stack[-1][1] == "private"
                stack.pop()
                if private_end and not was_hidden:
                    out.append(" " * (len(line) - len(line.lstrip())) + "};")
            depth -= 1
    while out and out[0].strip() in ("{", "}"):
        out.pop(0)
    while out and out[-1].strip() == "}":
        out.pop()
    return out


def main():
    doc = [
        "# API pública de Zio",
        "",
        "Se genera a partir de las cabeceras con `python tools/generar_api.py`. Todo vive en el espacio de nombres `zio`;",
        "`#include \"zio/zio.h\"` trae lo principal.",
        "",
    ]
    folders = sorted({p.parent.name for p in HEADERS.rglob("*.h") if p.parent != HEADERS})
    order = [m for m in MODULES if m in folders] + [f for f in folders if f not in MODULES]
    for folder in order:
        title, description = MODULES.get(folder, (folder, ""))
        doc.append(f"- [{title}](#{title.lower().replace(' ', '-')})")
    doc.append("")
    for folder in order:
        title, description = MODULES.get(folder, (folder, ""))
        doc += [f"## {title}", "", description, ""]
        for header in sorted((HEADERS / folder).glob("*.h")):
            body = public_part(header.read_text(encoding="utf-8-sig").splitlines())
            if not body:
                continue
            doc += [f"### `zio/{folder}/{header.name}`", "", "```cpp", *body, "```", ""]
    (ROOT / "docs" / "API.md").write_text("\n".join(doc), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
