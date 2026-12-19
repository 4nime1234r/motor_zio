# API pública de Zio

Se genera a partir de las cabeceras con `python tools/generar_api.py`. Todo vive en el espacio de nombres `zio`;
`#include "zio/zio.h"` trae lo principal.

- [Aplicación](#aplicación)
- [Plataforma](#plataforma)
- [Entrada](#entrada)
- [Eventos](#eventos)
- [Matemáticas](#matemáticas)
- [Dispositivo de dibujo](#dispositivo-de-dibujo)
- [Dibujo 2D](#dibujo-2d)
- [Pila de escenas](#pila-de-escenas)
- [Escenas 2D](#escenas-2d)
- [Escenas 3D](#escenas-3d)
- [Física 2D](#física-2d)
- [Física 3D](#física-3d)
- [Audio](#audio)
- [Interfaz](#interfaz)
- [Scripts](#scripts)
- [Recursos](#recursos)
- [Paquetes](#paquetes)
- [Red](#red)
- [Tareas](#tareas)
- [Preferencias](#preferencias)

## Aplicación

Bucle principal: hereda de `Application`, configura con `AppConfig` y llama a `run`.

### `zio/core/Application.h`

```cpp
class Application
{
    Application();
    virtual ~Application();
    Application(const Application&)            = delete;
    Application& operator=(const Application&) = delete;
    static Application* instance();
    bool run(AppConfig config);
    void requestExit();
    bool isRunning() const { return running_; }
    bool isRenderReady() const { return renderReady_; }
    bool isAudioReady() const { return audioReady_; }
    const AppConfig& config() const { return config_; }
    virtual bool onInit() = 0;
    virtual void onBeforeTick(float dt) {}
    virtual void onRender(float dt) {}
    virtual void onAfterTick(float dt) {}
    virtual void onShutdown() {}
    virtual bool onCloseRequested() { return true; }
};
```

### `zio/core/Config.h`

```cpp
struct AppConfig
{
    std::string title        = "Zio Application";
    std::uint32_t windowWidth  = 1280;
    std::uint32_t windowHeight = 720;
    std::uint32_t targetFps = 60;
    std::uint32_t msaaSamples = 4;
    bool enableRendering = true;
    bool requireRendering = false;
    bool enableAudio = true;
    bool enablePhysics = true;
};
```

## Plataforma

Ventana, modos de pantalla y selectores de archivos del sistema.

### `zio/platform/FileDialog.h`

```cpp
struct FileFilter
{
    std::string name;
    std::string pattern;
};
struct FileDialogOptions
{
    std::string title;
    std::string initialDirectory;
    std::string defaultName;
    std::vector<FileFilter> filters;
};
bool fileDialogAvailable();
std::optional<std::string> openFileDialog(const FileDialogOptions& options);
std::optional<std::string> saveFileDialog(const FileDialogOptions& options);
std::optional<std::string> pickFolderDialog(const FileDialogOptions& options);
```

### `zio/platform/Speech.h`

```cpp
bool speak(std::string_view utf8);
```

### `zio/platform/Window.h`

```cpp
enum class CursorShape
{
    Arrow,
    IBeam,
    ResizeHorizontal,
    ResizeVertical,
    Hand
};
enum class WindowMode
{
    Windowed,
    Maximized,
    Fullscreen
};
class Window
{
    Window();
    ~Window();
    Window(const Window&)            = delete;
    Window& operator=(const Window&) = delete;
    static Window& instance();
    bool create(std::string_view title, std::uint32_t width, std::uint32_t height);
    void destroy();
    bool isOpen() const;
    void pumpMessages();
    bool closeRequested() const;
    void cancelClose();
    bool isMinimized() const;
    bool consumeResize(std::uint32_t& outWidth, std::uint32_t& outHeight);
    void setCursor(CursorShape shape);
    void setTitle(std::string_view title);
    bool setMode(WindowMode mode);
    WindowMode mode() const;
    bool isFullscreen() const;
    bool toggleFullscreen();
    bool setSize(std::uint32_t width, std::uint32_t height);
    void* nativeHandle() const;
    float dpiScale() const;
    static float systemDpiScale();
    void setUiZoom(float zoom);
    float uiZoom() const;
    void setImeRect(float x, float y, float height);
    std::uint32_t width() const;
    std::uint32_t height() const;
};
```

## Entrada

Teclado, ratón y mandos.

### `zio/input/InputManager.h`

```cpp
class InputManager
{
    InputManager();
    ~InputManager();
    InputManager(const InputManager&)            = delete;
    InputManager& operator=(const InputManager&) = delete;
    static InputManager& instance();
    void update();
    bool isKeyDown(events::KeyCode code) const;
    bool isKeyPressed(events::KeyCode code) const;
    bool isKeyReleased(events::KeyCode code) const;
    math::Vec2 mousePosition() const;
    math::Vec2 mouseDelta() const;
    math::Vec2 mouseScrollDelta() const;
    bool isMouseButtonDown(events::MouseButton button) const;
    bool isMouseButtonPressed(events::MouseButton button) const;
    bool isMouseButtonReleased(events::MouseButton button) const;
    bool isGamepadConnected(int index) const;
    bool isGamepadButtonDown(int index, GamepadButton button) const;
    bool isGamepadButtonPressed(int index, GamepadButton button) const;
    bool isGamepadButtonReleased(int index, GamepadButton button) const;
    float gamepadAxis(int index, GamepadAxis axis) const;
};
```

### `zio/input/Types.h`

```cpp
inline constexpr int kMaxGamepads = 4;
enum class GamepadButton : std::uint8_t
{
    DPadUp = 0,
    DPadDown,
    DPadLeft,
    DPadRight,
    Start,
    Back,
    LeftThumb,
    RightThumb,
    LeftShoulder,
    RightShoulder,
    A,
    B,
    X,
    Y,
};
inline constexpr std::size_t kGamepadButtonCount = static_cast<std::size_t>(GamepadButton::Y) + 1;
enum class GamepadAxis : std::uint8_t
{
    LeftX = 0,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
};
inline constexpr std::size_t kGamepadAxisCount = static_cast<std::size_t>(GamepadAxis::RightTrigger) + 1;
```

## Eventos

Bus para suscribirse a eventos de entrada y del motor.

### `zio/events/EventBus.h`

```cpp
using ListenerId                        = std::uint32_t;
inline constexpr ListenerId kInvalidListenerId = 0;
class EventBus
{
    EventBus();
    ~EventBus();
    EventBus(const EventBus&)            = delete;
    EventBus& operator=(const EventBus&) = delete;
    static EventBus& instance();
    using KeyCallback         = std::function<void(const KeyEvent&)>;
    using MouseButtonCallback = std::function<void(const MouseButtonEvent&)>;
    using MouseMoveCallback   = std::function<void(const MouseMoveEvent&)>;
    using MouseScrollCallback = std::function<void(const MouseScrollEvent&)>;
    using TouchCallback       = std::function<void(const TouchEvent&)>;
    using TextCallback        = std::function<void(const TextEvent&)>;
    ListenerId onKey(KeyCallback callback);
    ListenerId onMouseButton(MouseButtonCallback callback);
    ListenerId onMouseMove(MouseMoveCallback callback);
    ListenerId onMouseScroll(MouseScrollCallback callback);
    ListenerId onTouch(TouchCallback callback);
    ListenerId onText(TextCallback callback);
    void unsubscribe(ListenerId id);
    void postKey(KeyCode code, bool down, bool repeat = false);
    void postMouseButton(MouseButton button, float x, float y, bool down);
    void postMouseMove(float x, float y, float dx, float dy);
    void postMouseScroll(float x, float y, float scrollX, float scrollY);
    void postTouch(TouchPhase phase, const TouchPoint* points, std::size_t count);
    void postText(char32_t codepoint);
    void dispatchPending();
};
```

### `zio/events/Types.h`

```cpp
enum class KeyCode : std::uint16_t
{
    Unknown = 0,
    Escape,
    Tab,
    Enter,
    Backspace,
    Space,
    Delete,
    Insert,
    CapsLock,
    Home,
    End,
    PageUp,
    PageDown,
    Left,
    Right,
    Up,
    Down,
    LeftShift,
    RightShift,
    LeftCtrl,
    RightCtrl,
    LeftAlt,
    RightAlt,
    Minus,
    Equal,
    LeftBracket,
    RightBracket,
    BackSlash,
    Semicolon,
    Apostrophe,
    Grave,
    Comma,
    Period,
    Slash,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
};
enum class MouseButton : std::uint8_t
{
    Left = 0,
    Right,
    Middle,
    Extra1,
    Extra2,
};
enum class TouchPhase : std::uint8_t
{
    Began,
    Moved,
    Ended,
    Cancelled,
};
inline constexpr std::size_t kMaxTouchPoints = 15;
struct TouchPoint
{
    int id  = -1;
    float x = 0.f;
    float y = 0.f;
};
struct KeyEvent
{
    KeyCode code;
    bool down;
    bool repeat;
};
struct MouseButtonEvent
{
    MouseButton button;
    float x, y;
    bool down;
};
struct MouseMoveEvent
{
    float x, y;
    float dx, dy;
};
struct MouseScrollEvent
{
    float x, y;
    float scrollX, scrollY;
};
struct TextEvent
{
    char32_t codepoint = 0;
};
struct TouchEvent
{
    TouchPhase phase;
    TouchPoint points[kMaxTouchPoints];
    std::size_t count = 0;
};
```

## Matemáticas

Vectores, matrices y cuaterniones.

### `zio/math/Mat3.h`

```cpp
struct Mat3
{
    float a = 1.f, b = 0.f;
    float c = 0.f, d = 1.f;
    float tx = 0.f, ty = 0.f;
    static constexpr Mat3 identity() { return Mat3{}; }
    static constexpr Mat3 translation(Vec2 t) { return Mat3{1.f, 0.f, 0.f, 1.f, t.x, t.y}; }
    static constexpr Mat3 scale(Vec2 s) { return Mat3{s.x, 0.f, 0.f, s.y, 0.f, 0.f}; }
    static Mat3 rotationDegrees(float degrees)
    {
        const float radians = degrees * (3.14159265358979323846f / 180.f);
        const float s        = std::sin(radians);
        const float cosv      = std::cos(radians);
        return Mat3{cosv, s, -s, cosv, 0.f, 0.f};
    }
    constexpr Mat3 operator*(const Mat3& rhs) const
    {
        return Mat3{
            a * rhs.a + b * rhs.c,
            a * rhs.b + b * rhs.d,
            c * rhs.a + d * rhs.c,
            c * rhs.b + d * rhs.d,
            a * rhs.tx + b * rhs.ty + tx,
            c * rhs.tx + d * rhs.ty + ty,
        };
    }
    constexpr Vec2 transformPoint(Vec2 p) const { return {a * p.x + b * p.y + tx, c * p.x + d * p.y + ty}; }
};
```

### `zio/math/Mat4.h`

```cpp
struct Mat4
{
    float m[4][4] = {
        {1.f, 0.f, 0.f, 0.f},
        {0.f, 1.f, 0.f, 0.f},
        {0.f, 0.f, 1.f, 0.f},
        {0.f, 0.f, 0.f, 1.f},
    };
    static constexpr Mat4 identity() { return Mat4{}; }
    static constexpr Mat4 translation(Vec3 t)
    {
        Mat4 result;
        result.m[0][3] = t.x;
        result.m[1][3] = t.y;
        result.m[2][3] = t.z;
        return result;
    }
    static constexpr Mat4 scale(Vec3 s)
    {
        Mat4 result;
        result.m[0][0] = s.x;
        result.m[1][1] = s.y;
        result.m[2][2] = s.z;
        return result;
    }
    static constexpr Mat4 rotation(const Quaternion& q)
    {
        const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        Mat4 result;
        result.m[0][0] = 1.f - 2.f * (yy + zz);
        result.m[0][1] = 2.f * (xy - wz);
        result.m[0][2] = 2.f * (xz + wy);
        result.m[1][0] = 2.f * (xy + wz);
        result.m[1][1] = 1.f - 2.f * (xx + zz);
        result.m[1][2] = 2.f * (yz - wx);
        result.m[2][0] = 2.f * (xz - wy);
        result.m[2][1] = 2.f * (yz + wx);
        result.m[2][2] = 1.f - 2.f * (xx + yy);
        return result;
    }
    static constexpr Mat4 orthographic(float left, float right, float bottom, float top, float nearZ, float farZ)
    {
        Mat4 result;
        result.m[0][0] = 2.f / (right - left);
        result.m[0][3] = -(right + left) / (right - left);
        result.m[1][1] = 2.f / (top - bottom);
        result.m[1][3] = -(top + bottom) / (top - bottom);
        result.m[2][2] = 1.f / (farZ - nearZ);
        result.m[2][3] = -nearZ / (farZ - nearZ);
        return result;
    }
    static Mat4 perspective(float fovYDegrees, float aspect, float nearZ, float farZ)
    {
        const float f = 1.f / std::tan(fovYDegrees * (3.14159265358979323846f / 180.f) * 0.5f);
        Mat4 result;
        result.m[0][0] = f / aspect;
        result.m[1][1] = f;
        result.m[2][2] = farZ / (nearZ - farZ);
        result.m[2][3] = nearZ * farZ / (nearZ - farZ);
        result.m[3][2] = -1.f;
        result.m[3][3] = 0.f;
        return result;
    }
    static Mat4 orthographic(float halfHeight, float aspect, float nearZ, float farZ)
    {
        Mat4 result;
        result.m[0][0] = 1.f / (halfHeight * aspect);
        result.m[1][1] = 1.f / halfHeight;
        result.m[2][2] = 1.f / (nearZ - farZ);
        result.m[2][3] = nearZ / (nearZ - farZ);
        return result;
    }
    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up)
    {
        const Vec3 f = (target - eye).normalized();
        const Vec3 s = f.cross(up).normalized();
        const Vec3 u = s.cross(f);
        Mat4 result;
        result.m[0][0] = s.x;  result.m[0][1] = s.y;  result.m[0][2] = s.z;  result.m[0][3] = -s.dot(eye);
        result.m[1][0] = u.x;  result.m[1][1] = u.y;  result.m[1][2] = u.z;  result.m[1][3] = -u.dot(eye);
        result.m[2][0] = -f.x; result.m[2][1] = -f.y; result.m[2][2] = -f.z; result.m[2][3] = f.dot(eye);
        return result;
    }
    constexpr Mat4 operator*(const Mat4& rhs) const
    {
        Mat4 result;
        for (int row = 0; row < 4; ++row)
        {
            for (int col = 0; col < 4; ++col)
            {
                float sum = 0.f;
                for (int k = 0; k < 4; ++k)
                    sum += m[row][k] * rhs.m[k][col];
                result.m[row][col] = sum;
            }
        }
        return result;
    }
    Mat4 inverseAffine() const
    {
        const float a = m[0][0], b = m[0][1], c = m[0][2];
        const float d = m[1][0], e = m[1][1], f = m[1][2];
        const float g = m[2][0], h = m[2][1], i = m[2][2];
        const float c00 = e * i - f * h;
        const float c01 = f * g - d * i;
        const float c02 = d * h - e * g;
        const float det = a * c00 + b * c01 + c * c02;
        if (std::fabs(det) < 1e-12f)
            return identity();
        const float inv = 1.f / det;
        Mat4 r;
        r.m[0][0] = c00 * inv;
        r.m[0][1] = (c * h - b * i) * inv;
        r.m[0][2] = (b * f - c * e) * inv;
        r.m[1][0] = c01 * inv;
        r.m[1][1] = (a * i - c * g) * inv;
        r.m[1][2] = (c * d - a * f) * inv;
        r.m[2][0] = c02 * inv;
        r.m[2][1] = (b * g - a * h) * inv;
        r.m[2][2] = (a * e - b * d) * inv;
        const float tx = m[0][3], ty = m[1][3], tz = m[2][3];
        r.m[0][3]      = -(r.m[0][0] * tx + r.m[0][1] * ty + r.m[0][2] * tz);
        r.m[1][3]      = -(r.m[1][0] * tx + r.m[1][1] * ty + r.m[1][2] * tz);
        r.m[2][3]      = -(r.m[2][0] * tx + r.m[2][1] * ty + r.m[2][2] * tz);
        return r;
    }
    constexpr Vec3 transformPoint(Vec3 p) const
    {
        return {
            m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
            m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
            m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3],
        };
    }
    constexpr Vec3 transformVector(Vec3 v) const
    {
        return {
            m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
            m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
            m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z,
        };
    }
    constexpr Mat4 transposed() const
    {
        Mat4 result;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                result.m[row][col] = m[col][row];
        return result;
    }
    const float* data() const { return &m[0][0]; }
};
```

### `zio/math/Quaternion.h`

```cpp
struct Quaternion
{
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    float w = 1.f;
    constexpr Quaternion() = default;
    constexpr Quaternion(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    static constexpr Quaternion identity() { return Quaternion{}; }
    static Quaternion fromAxisAngle(Vec3 axis, float degrees)
    {
        const Vec3 normAxis = axis.normalized();
        if (normAxis.length() == 0.f)
            return identity();
        const float radians  = degrees * (3.14159265358979323846f / 180.f);
        const float halfSin  = std::sin(radians * 0.5f);
        const float halfCos  = std::cos(radians * 0.5f);
        return Quaternion{normAxis.x * halfSin, normAxis.y * halfSin, normAxis.z * halfSin, halfCos};
    }
    static Quaternion fromEulerDegrees(Vec3 d)
    {
        return fromAxisAngle({0.f, 1.f, 0.f}, d.y) * fromAxisAngle({1.f, 0.f, 0.f}, d.x) *
               fromAxisAngle({0.f, 0.f, 1.f}, d.z);
    }
    Vec3 toEulerDegrees() const
    {
        const float xx = x * x, yy = y * y, zz = z * z;
        const float r12 = 2.f * (y * z - w * x);
        constexpr float kRad = 180.f / 3.14159265358979323846f;
        float pitch, yaw, roll;
        if (std::fabs(r12) > 0.999999f)
        {
            pitch = std::asin(r12 > 0.f ? -1.f : 1.f);
            yaw   = std::atan2(-2.f * (x * z - w * y), 1.f - 2.f * (yy + zz));
            roll  = 0.f;
        }
        else
        {
            pitch = std::asin(-r12);
            yaw   = std::atan2(2.f * (x * z + w * y), 1.f - 2.f * (xx + yy));
            roll  = std::atan2(2.f * (x * y + w * z), 1.f - 2.f * (xx + zz));
        }
        return {pitch * kRad, yaw * kRad, roll * kRad};
    }
    constexpr Quaternion operator*(const Quaternion& rhs) const
    {
        return Quaternion{
            w * rhs.x + x * rhs.w + y * rhs.z - z * rhs.y,
            w * rhs.y - x * rhs.z + y * rhs.w + z * rhs.x,
            w * rhs.z + x * rhs.y - y * rhs.x + z * rhs.w,
            w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z,
        };
    }
    constexpr float dot(const Quaternion& rhs) const { return x * rhs.x + y * rhs.y + z * rhs.z + w * rhs.w; }
    float length() const { return std::sqrt(dot(*this)); }
    Quaternion normalized() const
    {
        const float len = length();
        return len > 0.f ? Quaternion{x / len, y / len, z / len, w / len} : identity();
    }
    constexpr Quaternion conjugate() const { return {-x, -y, -z, w}; }
    Quaternion inverse() const
    {
        const float lenSq = dot(*this);
        if (lenSq <= 0.f)
            return identity();
        const float invLenSq = 1.f / lenSq;
        return Quaternion{-x * invLenSq, -y * invLenSq, -z * invLenSq, w * invLenSq};
    }
    constexpr Vec3 rotate(Vec3 v) const
    {
        const Vec3 qv{x, y, z};
        const Vec3 t = qv.cross(v) * 2.f;
        return v + t * w + qv.cross(t);
    }
    static Quaternion slerp(const Quaternion& a, const Quaternion& b, float t)
    {
        float cosTheta = a.dot(b);
        Quaternion end  = b;
        if (cosTheta < 0.f)
        {
            cosTheta = -cosTheta;
            end       = Quaternion{-b.x, -b.y, -b.z, -b.w};
        }
        constexpr float kEpsilon = 1e-4f;
        if (cosTheta > 1.f - kEpsilon)
        {
            return Quaternion{
                a.x + (end.x - a.x) * t,
                a.y + (end.y - a.y) * t,
                a.z + (end.z - a.z) * t,
                a.w + (end.w - a.w) * t,
            }
                .normalized();
        }
        const float theta          = std::acos(cosTheta);
        const float sinTheta       = std::sin(theta);
        const float weightA        = std::sin((1.f - t) * theta) / sinTheta;
        const float weightB        = std::sin(t * theta) / sinTheta;
        return Quaternion{
            a.x * weightA + end.x * weightB,
            a.y * weightA + end.y * weightB,
            a.z * weightA + end.z * weightB,
            a.w * weightA + end.w * weightB,
        };
    }
};
```

### `zio/math/Vec2.h`

```cpp
struct Vec2
{
    float x = 0.f;
    float y = 0.f;
    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}
    constexpr Vec2 operator+(const Vec2& rhs) const { return {x + rhs.x, y + rhs.y}; }
    constexpr Vec2 operator-(const Vec2& rhs) const { return {x - rhs.x, y - rhs.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2 operator*(const Vec2& rhs) const { return {x * rhs.x, y * rhs.y}; }
    constexpr Vec2& operator+=(const Vec2& rhs)
    {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }
    constexpr bool operator==(const Vec2&) const  = default;
    constexpr float dot(const Vec2& rhs) const { return x * rhs.x + y * rhs.y; }
    float length() const { return std::sqrt(dot(*this)); }
    static constexpr Vec2 zero() { return {0.f, 0.f}; }
    static constexpr Vec2 one() { return {1.f, 1.f}; }
};
```

### `zio/math/Vec3.h`

```cpp
struct Vec3
{
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr Vec3 operator+(const Vec3& rhs) const { return {x + rhs.x, y + rhs.y, z + rhs.z}; }
    constexpr Vec3 operator-(const Vec3& rhs) const { return {x - rhs.x, y - rhs.y, z - rhs.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator*(const Vec3& rhs) const { return {x * rhs.x, y * rhs.y, z * rhs.z}; }
    constexpr Vec3& operator+=(const Vec3& rhs)
    {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }
    constexpr bool operator==(const Vec3&) const = default;
    constexpr float dot(const Vec3& rhs) const { return x * rhs.x + y * rhs.y + z * rhs.z; }
    constexpr Vec3 cross(const Vec3& rhs) const
    {
        return {y * rhs.z - z * rhs.y, z * rhs.x - x * rhs.z, x * rhs.y - y * rhs.x};
    }
    float length() const { return std::sqrt(dot(*this)); }
    Vec3 normalized() const
    {
        const float len = length();
        return len > 0.f ? *this * (1.f / len) : *this;
    }
    static constexpr Vec3 zero() { return {0.f, 0.f, 0.f}; }
    static constexpr Vec3 one() { return {1.f, 1.f, 1.f}; }
    static constexpr Vec3 unitX() { return {1.f, 0.f, 0.f}; }
    static constexpr Vec3 unitY() { return {0.f, 1.f, 0.f}; }
    static constexpr Vec3 unitZ() { return {0.f, 0.f, 1.f}; }
};
```

## Dispositivo de dibujo

Capa sobre Vulkan: búferes, texturas, pipelines y lectura de la imagen.

### `zio/render/Device.h`

```cpp
class Device
{
    Device();
    ~Device();
    Device(const Device&)            = delete;
    Device& operator=(const Device&) = delete;
    static Device& instance();
    bool init(void* nativeWindow, std::uint32_t width, std::uint32_t height, std::uint32_t samples = 4);
    std::uint32_t sampleCount() const;
    void shutdown();
    bool isInitialized() const;
    bool resize(std::uint32_t width, std::uint32_t height);
    BufferHandle createBuffer(const BufferDesc& desc);
    void destroyBuffer(BufferHandle handle);
    bool updateBuffer(BufferHandle handle, const void* data, std::uint32_t sizeBytes);
    PipelineHandle createPipeline(const PipelineDesc& desc);
    void destroyPipeline(PipelineHandle handle);
    TextureHandle createTexture(const TextureDesc& desc);
    void destroyTexture(TextureHandle handle);
    void beginFrame(const ClearColor& clear);
    void bindPipeline(PipelineHandle pipeline);
    void bindVertexBuffer(BufferHandle buffer, std::uint32_t strideBytes);
    void bindTexture(TextureHandle texture, std::uint32_t slot = 0);
    void bindMaterialTextures(const TextureHandle textures[4], std::uint32_t boneOffset = 0);
    bool uploadBones(const void* data, std::uint32_t sizeBytes, std::uint32_t& outOffset);
    void bindSkinBuffer(BufferHandle buffer);
    static constexpr std::uint32_t kMaxBones = 128;
    void setPushConstants(const void* data, std::uint32_t sizeBytes);
    void bindInstanceBuffer(BufferHandle buffer);
    void draw(std::uint32_t vertexCount, std::uint32_t startVertex = 0, std::uint32_t instanceCount = 1);
    void setViewport(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height);
    void resetViewport();
    bool beginShadowPass();
    void endShadowPass();
    void bindShadowMap();
    std::uint32_t shadowMapSize() const;
    std::uint32_t shadowAtlasSize() const;
    void setShadowViewport(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height);
    RenderTargetHandle createRenderTarget(const RenderTargetDesc& desc);
    void destroyRenderTarget(RenderTargetHandle handle);
    TextureHandle renderTargetTexture(RenderTargetHandle handle) const;
    bool beginRenderTarget(RenderTargetHandle handle, const ClearColor& clear);
    void endRenderTarget(bool resumeMain = true);
    void resumeMainPass();
    bool bindUniformBlock(const void* data, std::uint32_t sizeBytes);
    void endFrame();
    bool readBackPixel(std::uint32_t x, std::uint32_t y, std::uint8_t outRgba[4]);
    bool readBackImage(assets::Image& out);
    void* nativeDevice() const;
    void* nativeContext() const;
    void* nativeInstance() const;
    void* nativePhysicalDevice() const;
    void* nativeQueue() const;
    std::uint32_t nativeQueueFamily() const;
    void* nativeRenderPass() const;
    std::uint32_t swapchainImageCount() const;
};
```

### `zio/render/Types.h`

```cpp
using BufferHandle   = std::uint32_t;
using PipelineHandle = std::uint32_t;
using TextureHandle  = std::uint32_t;
using RenderTargetHandle = std::uint32_t;
inline constexpr std::uint32_t kInvalidHandle = 0;
enum class BufferType
{
    Vertex,
    Index,
};
enum class BufferUsage
{
    Immutable,
    Dynamic,
};
struct BufferDesc
{
    BufferType type    = BufferType::Vertex;
    BufferUsage usage  = BufferUsage::Immutable;
    const void* data   = nullptr;
    std::size_t sizeBytes = 0;
};
enum class VertexFormat
{
    Float2,
    Float3,
    Float4,
    UShort4,
};
struct VertexAttribute
{
    const char* semanticName;
    std::uint32_t semanticIndex = 0;
    VertexFormat format         = VertexFormat::Float3;
    std::uint32_t offsetBytes   = 0;
};
struct PipelineDesc
{
    std::span<const std::uint32_t> vertexShaderSpirv;
    std::span<const std::uint32_t> pixelShaderSpirv;
    const VertexAttribute* attributes = nullptr;
    std::size_t attributeCount        = 0;
    std::uint32_t vertexStrideBytes   = 0;
    const VertexAttribute* instanceAttributes = nullptr;
    std::size_t instanceAttributeCount        = 0;
    std::uint32_t instanceStrideBytes         = 0;
    const VertexAttribute* skinAttributes     = nullptr;
    std::size_t skinAttributeCount            = 0;
    std::uint32_t skinStrideBytes             = 0;
    bool depthTest = false;
    bool depthWrite = true;
    bool cullBack = false;
    bool stencilOnce = false;
    bool shadowPass = false;
    bool postPass   = false;
};
struct RenderTargetDesc
{
    std::uint32_t width  = 0;
    std::uint32_t height = 0;
    bool scene           = false;
};
struct ClearColor
{
    float r = 0.f, g = 0.f, b = 0.f, a = 1.f;
};
enum class TextureFilter
{
    Point,
    Linear,
};
enum class TextureWrap
{
    Clamp,
    Repeat,
};
struct TextureDesc
{
    std::uint32_t width      = 0;
    std::uint32_t height     = 0;
    const void* pixelsRgba8  = nullptr;
    TextureFilter filter     = TextureFilter::Point;
    TextureWrap wrap         = TextureWrap::Clamp;
};
```

## Dibujo 2D

Lotes de sprites, texturas, color y atlas.

### `zio/renderer/Atlas.h`

```cpp
struct AtlasRegion
{
    std::string name;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};
class TextureAtlas
{
    static std::shared_ptr<TextureAtlas> load(const std::string& path, std::string* error = nullptr);
    static bool parse(const std::string& json, const std::string& directory, TextureAtlas& out, std::string* error = nullptr);
    const std::string& texturePath() const { return texture_; }
    int width() const { return width_; }
    int height() const { return height_; }
    const std::vector<AtlasRegion>& regions() const { return regions_; }
    const AtlasRegion* find(const std::string& name) const;
    std::string serialize(const std::string& textureFileName) const;
    void setSize(int width, int height)
    {
        width_  = width;
        height_ = height;
    }
    void addRegion(AtlasRegion region) { regions_.push_back(std::move(region)); }
};
struct AtlasPackOptions
{
    int maxSize = 4096;
    int padding = 1;
};
bool packAtlas(const std::vector<std::string>& images, const std::string& outputBase,
                       const AtlasPackOptions& options = {}, std::string* error = nullptr);
```

### `zio/renderer/BatchRenderer.h`

```cpp
class BatchRenderer
{
    BatchRenderer();
    ~BatchRenderer();
    BatchRenderer(const BatchRenderer&)            = delete;
    BatchRenderer& operator=(const BatchRenderer&) = delete;
    static BatchRenderer& instance();
    bool ensureInitialized();
    render::PipelineHandle defaultPipeline() const;
    void begin(std::uint32_t viewportWidth, std::uint32_t viewportHeight);
    void submitQuad(const std::array<math::Vec2, 4>& positionsPx, const std::array<math::Vec2, 4>& uvs, Color color,
                     render::TextureHandle texture, render::PipelineHandle pipeline = render::kInvalidHandle);
    void end();
    struct FrameStats
    {
        std::uint32_t drawCalls = 0;
        std::uint32_t quadCount = 0;
    };
    FrameStats lastFrameStats() const;
};
```

### `zio/renderer/Color.h`

```cpp
struct Color
{
    float r = 1.f, g = 1.f, b = 1.f, a = 1.f;
    static constexpr Color white() { return {1.f, 1.f, 1.f, 1.f}; }
    static constexpr Color black() { return {0.f, 0.f, 0.f, 1.f}; }
    static constexpr Color transparent() { return {1.f, 1.f, 1.f, 0.f}; }
};
```

### `zio/renderer/Texture.h`

```cpp
struct Texture
{
    render::TextureHandle handle = render::kInvalidHandle;
    std::uint32_t width          = 0;
    std::uint32_t height         = 0;
};
using TextureLoadCallback = std::function<void(std::shared_ptr<Texture>)>;
class TextureCache
{
    TextureCache();
    ~TextureCache();
    TextureCache(const TextureCache&)            = delete;
    TextureCache& operator=(const TextureCache&) = delete;
    static TextureCache& instance();
    std::shared_ptr<Texture> loadSync(std::string_view path);
    std::shared_ptr<Texture> loadSync(std::string_view path, render::TextureFilter filter, render::TextureWrap wrap);
    std::shared_ptr<Texture> loadFromMemory(std::string_view key, const std::uint8_t* data, std::size_t size,
                                            render::TextureFilter filter, render::TextureWrap wrap);
    void loadAsync(std::string path, TextureLoadCallback onLoaded);
    std::size_t liveCount() const;
};
```

## Pila de escenas

Cambiar, apilar y quitar escenas.

### `zio/scene/IScene.h`

```cpp
class IScene
{
    virtual ~IScene() = default;
    virtual void onEnter() {}
    virtual void onExit() {}
    virtual void onPause() {}
    virtual void onResume() {}
    virtual void update(float dt) {}
};
```

### `zio/scene/SceneStack.h`

```cpp
class SceneStack
{
    SceneStack()  = default;
    ~SceneStack() = default;
    SceneStack(const SceneStack&)            = delete;
    SceneStack& operator=(const SceneStack&) = delete;
    static SceneStack& instance();
    template <typename SceneT, typename... Args>
    SceneT* run(Args&&... args)
    {
        auto built  = std::make_unique<SceneT>(std::forward<Args>(args)...);
        SceneT* ptr = built.get();
        runScene(std::move(built));
        return ptr;
    }
    template <typename SceneT, typename... Args>
    SceneT* replace(Args&&... args)
    {
        auto built  = std::make_unique<SceneT>(std::forward<Args>(args)...);
        SceneT* ptr = built.get();
        replaceScene(std::move(built));
        return ptr;
    }
    template <typename SceneT, typename... Args>
    SceneT* push(Args&&... args)
    {
        auto built  = std::make_unique<SceneT>(std::forward<Args>(args)...);
        SceneT* ptr = built.get();
        pushScene(std::move(built));
        return ptr;
    }
    void pop();
    void popToRoot();
    void runScene(std::unique_ptr<IScene> scene);
    void replaceScene(std::unique_ptr<IScene> scene);
    void pushScene(std::unique_ptr<IScene> scene);
    void update(float dt);
    IScene* current() const;
    std::size_t depth() const;
};
```

## Escenas 2D

Nodos, sprites, texto, mosaicos y partículas.

### `zio/scene2d/Label.h`

```cpp
class Label final : public Node
{
    Label();
    explicit Label(std::string text, std::string fontFamily = "Segoe UI", float fontSizePx = 24.f);
    ~Label() override;
    Label(const Label&)            = delete;
    Label& operator=(const Label&) = delete;
    void setText(std::string text);
    const std::string& text() const { return text_; }
    void setFont(std::string fontFamily, float fontSizePx);
    const std::string& fontFamily() const { return fontFamily_; }
    float fontSizePx() const { return fontSizePx_; }
    void setColor(renderer::Color color);
    renderer::Color color() const { return color_; }
    void onDraw() override;
};
```

### `zio/scene2d/Node.h`

```cpp
class Node
{
    Node()          = default;
    virtual ~Node() = default;
    Node(const Node&)            = delete;
    Node& operator=(const Node&) = delete;
    void setName(std::string name) { name_ = std::move(name); }
    const std::string& name() const { return name_; }
    void setPosition(math::Vec2 position);
    math::Vec2 position() const { return position_; }
    void setRotation(float degrees);
    float rotation() const { return rotationDegrees_; }
    void setScale(math::Vec2 scale);
    math::Vec2 scale() const { return scale_; }
    void setAnchorPoint(math::Vec2 anchor);
    math::Vec2 anchorPoint() const { return anchor_; }
    void setContentSize(math::Vec2 size);
    math::Vec2 contentSize() const { return contentSize_; }
    void setVisible(bool visible) { visible_ = visible; }
    bool isVisible() const { return visible_; }
    void setLocalZOrder(int zOrder);
    int localZOrder() const { return zOrder_; }
    Node* addChild(std::unique_ptr<Node> child);
    template <typename NodeT, typename... Args>
    NodeT* addChild(Args&&... args)
    {
        auto child = std::make_unique<NodeT>(std::forward<Args>(args)...);
        NodeT* ptr = child.get();
        addChild(std::move(child));
        return ptr;
    }
    std::unique_ptr<Node> removeChild(Node* child);
    void removeAllChildren();
    const std::vector<std::unique_ptr<Node>>& children() const { return children_; }
    Node* parent() const { return parent_; }
    const math::Mat3& localMatrix() const;
    const math::Mat3& worldMatrix() const { return worldMatrix_; }
    void updateWorldMatrix(const math::Mat3& parentWorld);
    virtual void update(float dt) {}
    virtual void onDraw() {}
    void visit();
};
```

### `zio/scene2d/ParticleEmitter.h`

```cpp
struct ParticleSettings
{
    float rate         = 30.f;
    int maxParticles   = 500;
    float lifeMin      = 0.8f;
    float lifeMax      = 1.4f;
    float speedMin     = 40.f;
    float speedMax     = 90.f;
    float angle        = -90.f;
    float spread       = 30.f;
    math::Vec2 gravity = {0.f, 0.f};
    float sizeStart    = 12.f;
    float sizeEnd      = 2.f;
    float spinMin      = 0.f;
    float spinMax      = 0.f;
    renderer::Color colorStart = {1.f, 0.8f, 0.3f, 1.f};
    renderer::Color colorEnd   = {1.f, 0.2f, 0.f, 0.f};
    bool localSpace    = false;
    bool oneShot       = false;
    int burstCount     = 0;
};
class ParticleEmitter final : public Node
{
    ParticleEmitter() = default;
    ParticleSettings& settings() { return settings_; }
    const ParticleSettings& settings() const { return settings_; }
    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    void setTexture(std::shared_ptr<renderer::Texture> texture) { texture_ = std::move(texture); }
    void setEmitting(bool emitting) { emitting_ = emitting; }
    bool isEmitting() const { return emitting_; }
    void burst(int count);
    void reset();
    void seed(std::uint32_t value) { rng_ = value ? value : 1u; }
    int particleCount() const { return static_cast<int>(particles_.size()); }
    void setPipeline(render::PipelineHandle pipeline) { pipeline_ = pipeline; }
    void update(float dt) override;
    void onDraw() override;
};
```

### `zio/scene2d/Scene2D.h`

```cpp
class Scene2D : public scene::IScene
{
    Scene2D()           = default;
    ~Scene2D() override = default;
    Node& root() { return root_; }
    const Node& root() const { return root_; }
    void update(float dt) override;
    void draw();
};
```

### `zio/scene2d/SceneIO.h`

```cpp
std::string serializeScene(const Node& root);
bool saveSceneFile(const Node& root, const std::string& path, std::string* error = nullptr);
bool deserializeScene(Node& root, std::string_view json, std::string* error = nullptr);
bool loadSceneFile(Node& root, const std::string& path, std::string* error = nullptr);
```

### `zio/scene2d/Sprite.h`

```cpp
struct SpriteAnimation
{
    std::string name;
    int firstFrame = 0;
    int lastFrame  = 0;
    float fps      = 10.f;
    bool loop      = true;
};
class Sprite final : public Node
{
    Sprite();
    explicit Sprite(std::string_view path);
    void setTexture(std::shared_ptr<renderer::Texture> texture);
    const std::shared_ptr<renderer::Texture>& texture() const { return texture_; }
    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    void setColor(renderer::Color color) { color_ = color; }
    renderer::Color color() const { return color_; }
    void setPipeline(render::PipelineHandle pipeline) { pipeline_ = pipeline; }
    render::PipelineHandle pipeline() const { return pipeline_; }
    void setSheet(int columns, int rows);
    int sheetColumns() const { return columns_; }
    int sheetRows() const { return rows_; }
    int frameCount() const { return columns_ * rows_; }
    void setFrame(int frame);
    int frame() const { return frame_; }
    bool setAtlasRegion(const std::string& atlasPath, const std::string& region);
    void setRegion(int x, int y, int w, int h);
    void clearRegion();
    bool hasRegion() const { return hasRegion_; }
    const std::string& atlasPath() const { return atlasPath_; }
    const std::string& regionName() const { return regionName_; }
    void addAnimation(SpriteAnimation animation);
    void clearAnimations();
    const std::vector<SpriteAnimation>& animations() const { return animations_; }
    bool play(const std::string& name, bool restart = false);
    void stop();
    bool isPlaying() const { return playing_; }
    const std::string& currentAnimation() const { return current_; }
    void setAnimationSpeed(float speed) { speed_ = speed; }
    float animationSpeed() const { return speed_; }
    void update(float dt) override;
    void onDraw() override;
};
```

### `zio/scene2d/TileMap.h`

```cpp
class TileMap final : public Node
{
    TileMap() = default;
    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    void setTexture(std::shared_ptr<renderer::Texture> texture);
    const std::shared_ptr<renderer::Texture>& texture() const { return texture_; }
    void setTileset(int columns, int rows);
    int tilesetColumns() const { return columns_; }
    int tilesetRows() const { return rows_; }
    int tileCount() const { return columns_ * rows_; }
    void setTileSize(math::Vec2 size);
    math::Vec2 tileSize() const { return tileSize_; }
    void setMapSize(int width, int height);
    int mapWidth() const { return width_; }
    int mapHeight() const { return height_; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }
    void setTile(int x, int y, int tile);
    int tile(int x, int y) const;
    void fill(int tile);
    void clear() { fill(-1); }
    const std::vector<int>& tiles() const { return tiles_; }
    void setTiles(std::vector<int> tiles);
    bool cellAt(math::Vec2 localPoint, int& x, int& y) const;
    math::Vec2 cellOrigin(int x, int y) const;
    void setColor(renderer::Color color) { color_ = color; }
    renderer::Color color() const { return color_; }
    void setPipeline(render::PipelineHandle pipeline) { pipeline_ = pipeline; }
    void onDraw() override;
};
```

## Escenas 3D

Nodos, mallas, cámara, luces, animación y guardado.

### `zio/scene3d/AnimationGraph.h`

```cpp
enum class Compare
{
    Greater,
    Less,
    Equal,
    IsTrue,
    IsFalse,
    Trigger
};
struct GraphState
{
    std::string name;
    std::string clip;
    bool loop    = true;
    float speed  = 1.f;
};
struct GraphTransition
{
    std::string from;
    std::string to;
    std::string parameter;
    Compare compare = Compare::Trigger;
    float value     = 0.f;
    float fade      = 0.2f;
};
struct GraphChange
{
    std::string state;
    std::string clip;
    bool loop   = true;
    float speed = 1.f;
    float fade  = 0.f;
};
class AnimationGraph
{
    void addState(std::string name, std::string clip, bool loop = true, float speed = 1.f);
    void addTransition(GraphTransition transition);
    void setInitial(const std::string& name) { initial_ = name; }
    void setFloat(const std::string& name, float value) { floats_[name] = value; }
    void setBool(const std::string& name, bool value) { bools_[name] = value; }
    void trigger(const std::string& name) { triggers_[name] = true; }
    float getFloat(const std::string& name) const;
    bool getBool(const std::string& name) const;
    bool update(GraphChange& change);
    void reset() { current_.clear(); }
    const std::string& currentState() const { return current_; }
    const std::vector<GraphState>& states() const { return states_; }
};
```

### `zio/scene3d/Camera.h`

```cpp
struct Camera
{
    math::Vec3 position = {0.f, 0.f, 5.f};
    math::Vec3 target   = {0.f, 0.f, 0.f};
    math::Vec3 up       = {0.f, 1.f, 0.f};
    float fovYDegrees = 60.f;
    bool orthographic = false;
    float orthoSize   = 5.f;
    float nearZ       = 0.1f;
    float farZ        = 1000.f;
    math::Mat4 viewMatrix() const { return math::Mat4::lookAt(position, target, up); }
    math::Mat4 projectionMatrix(float aspect) const
    {
        if (orthographic)
            return math::Mat4::orthographic(orthoSize, aspect, nearZ, farZ);
        return math::Mat4::perspective(fovYDegrees, aspect, nearZ, farZ);
    }
};
```

### `zio/scene3d/Mesh.h`

```cpp
struct Vertex3D
{
    math::Vec3 position;
    math::Vec3 normal;
    float u = 0.f;
    float v = 0.f;
    float r = 1.f;
    float g = 1.f;
    float b = 1.f;
    float a = 1.f;
};
enum class AlphaMode
{
    Opaque,
    Mask,
    Blend
};
inline constexpr const char* kEmbeddedPrefix = "embedded:";
struct Material
{
    float metallic          = 0.f;
    float roughness         = 1.f;
    float emissive[3]       = {0.f, 0.f, 0.f};
    float normalScale       = 1.f;
    float occlusionStrength = 1.f;
    AlphaMode alphaMode     = AlphaMode::Opaque;
    float alphaCutoff       = 0.5f;
    bool doubleSided        = false;
    std::string normalTexture;
    std::string metallicRoughnessTexture;
    std::string emissiveTexture;
    std::string occlusionTexture;
};
struct SubMesh
{
    std::size_t first = 0;
    std::size_t count = 0;
    float baseColor[4] = {1.f, 1.f, 1.f, 1.f};
    std::string texturePath;
    Material material;
};
struct MorphTarget
{
    std::string name;
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> normals;
};
enum class FileLightType
{
    Point,
    Spot,
    Directional
};
struct MorphClip
{
    std::string name;
    std::vector<float> times;
    std::vector<float> values;
    bool step      = false;
    float duration = 0.f;
};
struct FileLight
{
    std::string name;
    FileLightType type = FileLightType::Point;
    float color[3]     = {1.f, 1.f, 1.f};
    float intensity    = 1.f;
    float range        = 0.f;
    float innerAngleDegrees = 0.f;
    float outerAngleDegrees = 45.f;
    math::Mat4 world;
};
struct FileCamera
{
    std::string name;
    bool orthographic  = false;
    float fovYDegrees  = 60.f;
    float orthoSize    = 5.f;
    float nearZ        = 0.1f;
    float farZ         = 1000.f;
    math::Mat4 world;
};
struct GpuId
{
    std::uint64_t value = 0;
    GpuId() = default;
    GpuId(const GpuId&) {}
    GpuId& operator=(const GpuId&) { return *this; }
    ~GpuId();
};
class Mesh
{
    std::vector<Vertex3D> vertices;
    std::vector<SubMesh> parts;
    float baseColor[4] = {1.f, 1.f, 1.f, 1.f};
    std::string texturePath;
    Material material;
    std::map<std::string, std::vector<std::uint8_t>> embeddedImages;
    std::vector<MorphTarget> morphTargets;
    std::vector<float> morphWeights;
    std::vector<MorphClip> morphClips;
    std::vector<FileCamera> cameras;
    std::vector<FileLight> lights;
    std::shared_ptr<Skin> skin;
    bool dynamic = false;
    mutable GpuId gpu;
    static std::shared_ptr<Mesh> cube(float size = 1.f);
    static std::shared_ptr<Mesh> loadGltf(const std::string& path, std::string* error = nullptr);
    static std::shared_ptr<Mesh> loadObj(const std::string& path, std::string* error = nullptr);
    static std::shared_ptr<Mesh> fromSource(std::string_view source, std::string* error = nullptr);
};
```

### `zio/scene3d/Node3D.h`

```cpp
class Renderer3D;
class Node3D
{
    Node3D() = default;
    virtual ~Node3D();
    Node3D(const Node3D&)            = delete;
    Node3D& operator=(const Node3D&) = delete;
    void setName(std::string name) { name_ = std::move(name); }
    const std::string& name() const { return name_; }
    void setPosition(math::Vec3 position) { position_ = position; }
    math::Vec3 position() const { return position_; }
    void setRotation(math::Quaternion rotation) { rotation_ = rotation.normalized(); }
    math::Quaternion rotation() const { return rotation_; }
    void setScale(math::Vec3 scale) { scale_ = scale; }
    math::Vec3 scale() const { return scale_; }
    void setVisible(bool visible) { visible_ = visible; }
    bool isVisible() const { return visible_; }
    void markForDestroy() { destroyPending_ = true; }
    bool destroyPending() const { return destroyPending_; }
    std::size_t removeDestroyed();
    Node3D* addChild(std::unique_ptr<Node3D> child);
    template <typename NodeT, typename... Args>
    NodeT* addChild(Args&&... args)
    {
        auto child  = std::make_unique<NodeT>(std::forward<Args>(args)...);
        NodeT* ptr  = child.get();
        addChild(std::move(child));
        return ptr;
    }
    std::unique_ptr<Node3D> removeChild(Node3D* child);
    void removeAllChildren();
    const std::vector<std::unique_ptr<Node3D>>& children() const { return children_; }
    Node3D* parent() const { return parent_; }
    math::Mat4 localMatrix() const;
    const math::Mat4& worldMatrix() const { return worldMatrix_; }
    void updateWorldMatrix(const math::Mat4& parentWorld);
    virtual void update(float dt) {}
    struct ScriptSlot
    {
        std::string name;
        std::unique_ptr<scripting::Script> instance;
        bool started = false;
        bool failed = false;
        unsigned tried = 0;
    };
    bool addScript(const std::string& name);
    bool removeScript(const std::string& name);
    bool hasScript(const std::string& name) const;
    std::vector<std::string> scriptNames() const;
    const std::vector<ScriptSlot>& scripts() const { return scripts_; }
    void runScripts(float dt);
    void releaseScripts();
    void visit(Renderer3D& renderer);
    virtual void onDraw(Renderer3D& renderer) {}
};
class MeshNode final : public Node3D
{
    MeshNode() = default;
    explicit MeshNode(std::string source) { setMeshSource(std::move(source)); }
    bool setMeshSource(std::string source, std::string* error = nullptr);
    const std::string& meshSource() const { return meshSource_; }
    void setMesh(std::shared_ptr<Mesh> mesh);
    const std::shared_ptr<Mesh>& mesh() const { return mesh_; }
    void setColor(renderer::Color color) { color_ = color; }
    renderer::Color color() const { return color_; }
    void setTexturePath(std::string path);
    const std::string& texturePath() const { return texturePath_; }
    bool hasTexture() const { return texture_ != nullptr; }
    void setUvScale(math::Vec2 scale) { uvScale_ = scale; }
    math::Vec2 uvScale() const { return uvScale_; }
    void setCastShadow(bool cast) { castShadow_ = cast; }
    bool castShadow() const { return castShadow_; }
    struct MaterialOverride
    {
        float metallic          = 0.f;
        float roughness         = 1.f;
        float emissive[3]       = {0.f, 0.f, 0.f};
        float normalScale       = 1.f;
        float occlusionStrength = 1.f;
        AlphaMode alphaMode     = AlphaMode::Opaque;
        float alphaCutoff       = 0.5f;
        bool doubleSided        = false;
    };
    bool hasMaterialOverride() const { return hasOverride_; }
    const MaterialOverride& materialOverride() const { return override_; }
    MaterialOverride effectiveMaterial() const;
    void setMaterialOverride(const MaterialOverride& material)
    {
        override_    = material;
        hasOverride_ = true;
    }
    void clearMaterialOverride() { hasOverride_ = false; }
    std::size_t morphTargetCount() const { return mesh_ ? mesh_->morphTargets.size() : 0; }
    const std::string& morphTargetName(std::size_t index) const;
    void setMorphWeight(std::size_t index, float weight);
    float morphWeight(std::size_t index) const { return index < morphWeights_.size() ? morphWeights_[index] : 0.f; }
    std::size_t addLayer(const std::string& rootJoint = {});
    bool playLayer(std::size_t layer, const std::string& clip, bool loop = true);
    void stopLayer(std::size_t layer);
    void setLayerWeight(std::size_t layer, float weight);
    float layerWeight(std::size_t layer) const;
    std::size_t layerCount() const { return layers_.size(); }
    void removeLayers();
    void setAnimationGraph(std::shared_ptr<AnimationGraph> graph);
    const std::shared_ptr<AnimationGraph>& animationGraph() const { return graph_; }
    const std::vector<math::Mat4>& skinMatrices() const { return skinMatrices_; }
    std::vector<std::string> morphAnimationNames() const;
    bool playMorphAnimation(const std::string& name, bool loop = true);
    void stopMorphAnimation() { morphPlaying_ = false; }
    bool isMorphAnimationPlaying() const { return morphPlaying_; }
    std::size_t addFileLights();
    bool fileCamera(std::size_t index, Camera& out) const;
    bool hasSkeleton() const { return mesh_ && mesh_->skin; }
    std::vector<std::string> animationNames() const;
    bool playAnimation(const std::string& name, bool loop = true, float fadeSeconds = 0.f);
    bool isBlending() const { return fadeDuration_ > 0.f && fadeElapsed_ < fadeDuration_; }
    void stopAnimation();
    bool isAnimationPlaying() const { return animPlaying_; }
    const std::string& currentAnimation() const { return animName_; }
    bool animationLoops() const { return animLoop_; }
    void setAnimationLoop(bool loop) { animLoop_ = loop; }
    void setAnimationSpeed(float speed) { animSpeed_ = speed; }
    float animationSpeed() const { return animSpeed_; }
    void setAnimationTime(float seconds);
    float animationTime() const { return animTime_; }
    void update(float dt) override;
    void onDraw(Renderer3D& renderer) override;
};
class PrefabNode final : public Node3D
{
    PrefabNode() = default;
    bool setSource(std::string source, std::string* error = nullptr);
    const std::string& source() const { return source_; }
    bool reload(std::string* error = nullptr);
};
class LightNode final : public Node3D
{
    LightNode() = default;
    void setLightType(LightType type) { type_ = type; }
    LightType lightType() const { return type_; }
    void setColor(renderer::Color color) { color_ = color; }
    renderer::Color color() const { return color_; }
    void setIntensity(float intensity) { intensity_ = intensity; }
    float intensity() const { return intensity_; }
    void setRange(float range) { range_ = range; }
    float range() const { return range_; }
    void setInnerAngle(float degrees) { inner_ = degrees; }
    float innerAngle() const { return inner_; }
    void setOuterAngle(float degrees) { outer_ = degrees; }
    float outerAngle() const { return outer_; }
    void setCastShadow(bool cast) { castShadow_ = cast; }
    bool castShadow() const { return castShadow_; }
    void setShadowOpacity(float opacity) { shadowOpacity_ = opacity; }
    float shadowOpacity() const { return shadowOpacity_; }
    void onDraw(Renderer3D& renderer) override;
};
```

### `zio/scene3d/Renderer3D.h`

```cpp
enum class LineMode
{
    Overlay,
    DepthTested
};
struct Light
{
    math::Vec3 direction = {-0.4f, -1.f, -0.6f};
    float ambient = 0.25f;
    bool shadows = false;
    float shadowOpacity = 0.45f;
    float shadowDistance = 60.f;
};
enum class LightType
{
    Point,
    Spot
};
struct LocalLight
{
    LightType type          = LightType::Point;
    math::Vec3 position     = math::Vec3::zero();
    math::Vec3 direction    = {0.f, -1.f, 0.f};
    renderer::Color color   = renderer::Color::white();
    float intensity         = 1.f;
    float range             = 10.f;
    float innerAngleDegrees = 20.f;
    float outerAngleDegrees = 35.f;
    bool shadows            = false;
    float shadowOpacity     = 1.f;
};
inline constexpr std::size_t kMaxLocalLights = 8;
enum class SkyMode
{
    None,
    Gradient,
    Panorama
};
enum class FogMode
{
    None,
    Linear,
    Exponential
};
struct Environment
{
    SkyMode sky              = SkyMode::None;
    renderer::Color zenith   = {0.25f, 0.45f, 0.80f, 1.f};
    renderer::Color horizon  = {0.75f, 0.82f, 0.90f, 1.f};
    renderer::Color ground   = {0.28f, 0.26f, 0.24f, 1.f};
    std::string panorama;
    FogMode fog              = FogMode::None;
    renderer::Color fogColor = {0.70f, 0.75f, 0.80f, 1.f};
    float fogDensity         = 0.02f;
    float fogStart           = 20.f;
    float fogEnd             = 120.f;
    bool bloom               = false;
    float bloomThreshold     = 0.8f;
    float bloomIntensity     = 0.6f;
    float exposure           = 1.f;
    float contrast           = 1.f;
    float saturation         = 1.f;
    renderer::Color tint     = renderer::Color::white();
    bool needsPostProcess() const
    {
        return bloom || exposure != 1.f || contrast != 1.f || saturation != 1.f || tint.r != 1.f || tint.g != 1.f ||
               tint.b != 1.f;
    }
};
struct MeshStyle
{
    renderer::Color color = renderer::Color::white();
    render::TextureHandle texture = render::kInvalidHandle;
    math::Vec2 uvScale            = math::Vec2::one();
    bool castShadow               = true;
    float metallic                = 0.f;
    float roughness               = 1.f;
    float emissive[3]             = {0.f, 0.f, 0.f};
    float normalScale             = 1.f;
    float occlusionStrength       = 1.f;
    const std::vector<math::Mat4>* bones = nullptr;
    AlphaMode alphaMode           = AlphaMode::Opaque;
    float alphaCutoff             = 0.5f;
    bool doubleSided              = false;
    render::TextureHandle normalTexture            = render::kInvalidHandle;
    render::TextureHandle metallicRoughnessTexture = render::kInvalidHandle;
    render::TextureHandle emissiveTexture          = render::kInvalidHandle;
    render::TextureHandle occlusionTexture         = render::kInvalidHandle;
};
class Renderer3D
{
    Renderer3D();
    ~Renderer3D();
    Renderer3D(const Renderer3D&)            = delete;
    Renderer3D& operator=(const Renderer3D&) = delete;
    static Renderer3D& instance();
    bool ensureInitialized();
    void begin(const Camera& camera, const Light& light, std::uint32_t viewportWidth, std::uint32_t viewportHeight,
               std::uint32_t viewportX = 0, std::uint32_t viewportY = 0);
    void drawMesh(const Mesh& mesh, const math::Mat4& world, const MeshStyle& style);
    void drawMeshPart(const Mesh& mesh, std::size_t firstVertex, std::size_t vertexCount, const math::Mat4& world,
                      const MeshStyle& style);
    void drawMesh(const Mesh& mesh, const math::Mat4& world, renderer::Color color)
    {
        MeshStyle style;
        style.color = color;
        drawMesh(mesh, world, style);
    }
    void addLight(const LocalLight& light);
    void setEnvironment(const Environment& environment);
    void drawLine(math::Vec3 a, math::Vec3 b, renderer::Color color, float widthPixels = 2.f,
                  LineMode mode = LineMode::Overlay);
    void drawLine(math::Vec3 a, math::Vec3 b, renderer::Color colorA, renderer::Color colorB, float widthPixels,
                  LineMode mode = LineMode::Overlay);
    void end();
    std::size_t culledLastFrame() const;
    std::size_t instancedLastFrame() const;
    bool gpuSkinningAvailable() const;
    std::size_t skinnedLastFrame() const;
    static void releaseMeshBuffers(std::uint64_t id);
};
```

### `zio/scene3d/Scene3D.h`

```cpp
class Scene3D : public scene::IScene
{
    Scene3D()           = default;
    ~Scene3D() override = default;
    Node3D& root() { return root_; }
    const Node3D& root() const { return root_; }
    Camera& camera() { return camera_; }
    const Camera& camera() const { return camera_; }
    Environment& environment() { return environment_; }
    const Environment& environment() const { return environment_; }
    Light& light() { return light_; }
    const Light& light() const { return light_; }
    void update(float dt) override;
    void draw(std::uint32_t viewportWidth, std::uint32_t viewportHeight);
};
```

### `zio/scene3d/SceneIO3D.h`

```cpp
std::string serializeScene3D(const Scene3D& scene);
bool saveScene3DFile(const Scene3D& scene, const std::string& path, std::string* error = nullptr);
bool deserializeScene3D(Scene3D& scene, std::string_view json, std::string* error = nullptr);
bool loadScene3DFile(Scene3D& scene, const std::string& path, std::string* error = nullptr);
std::string serializeNode3D(const Node3D& node);
std::unique_ptr<Node3D> deserializeNode3D(std::string_view json, std::string* error = nullptr);
```

### `zio/scene3d/Skeleton.h`

```cpp
class Mesh;
constexpr int kMaxInfluences = 8;
struct SkinJoint
{
    std::string name;
    int parent = -1;
    math::Vec3 translation       = math::Vec3::zero();
    math::Quaternion rotation    = math::Quaternion::identity();
    math::Vec3 scale             = math::Vec3::one();
    math::Mat4 parentTransform   = math::Mat4::identity();
    math::Mat4 inverseBind       = math::Mat4::identity();
};
enum class AnimationPath
{
    Translation,
    Rotation,
    Scale
};
enum class Interpolation
{
    Linear,
    Step,
    CubicSpline
};
struct AnimationChannel
{
    int joint                = 0;
    AnimationPath path       = AnimationPath::Translation;
    Interpolation interpolation = Interpolation::Linear;
    std::vector<float> times;
    std::vector<float> values;
};
struct AnimationClip
{
    std::string name;
    float duration = 0.f;
    std::vector<AnimationChannel> channels;
};
struct VertexSkin
{
    std::uint16_t joints[kMaxInfluences] = {};
    float weights[kMaxInfluences]        = {};
};
struct JointPose
{
    math::Vec3 translation;
    math::Quaternion rotation;
    math::Vec3 scale;
};
struct Skin
{
    std::vector<SkinJoint> joints;
    std::vector<AnimationClip> clips;
    std::vector<VertexSkin> vertices;
    const AnimationClip* findClip(const std::string& name) const;
    void restPose(std::vector<JointPose>& out) const;
    void samplePose(const AnimationClip* clip, float time, std::vector<JointPose>& out) const;
    static void blendPoses(const std::vector<JointPose>& from, const std::vector<JointPose>& to, float t,
                           std::vector<JointPose>& out);
    std::vector<float> jointMask(const std::string& rootJoint) const;
    static void blendMasked(std::vector<JointPose>& base, const std::vector<JointPose>& overlay,
                            const std::vector<float>& weights);
    void skinMatrices(const std::vector<JointPose>& pose, std::vector<math::Mat4>& out) const;
    void skinMatrices(const AnimationClip* clip, float time, std::vector<math::Mat4>& out) const;
    void apply(const Mesh& bind, const std::vector<math::Mat4>& skinMatrices, Mesh& out) const;
};
```

## Física 2D

Cuerpos, formas, articulaciones y triggers.

### `zio/physics/Collision.h`

```cpp
struct Manifold
{
    bool colliding      = false;
    math::Vec2 normal   = math::Vec2::zero();
    float penetration   = 0.f;
};
Manifold testAABBvsAABB(const AABB& a, const AABB& b);
Manifold testCircleVsCircle(const Circle& a, const Circle& b);
Manifold testAABBvsCircle(const AABB& box, const Circle& circle);
Manifold testShapes(const Shape& a, const Shape& b);
```

### `zio/physics/Shapes.h`

```cpp
struct AABB
{
    math::Vec2 min;
    math::Vec2 max;
    static constexpr AABB fromHalfExtents(math::Vec2 halfExtents) { return {halfExtents * -1.f, halfExtents}; }
    static constexpr AABB fromMinMax(math::Vec2 min, math::Vec2 max) { return {min, max}; }
    constexpr math::Vec2 center() const { return (min + max) * 0.5f; }
    constexpr math::Vec2 halfExtents() const { return (max - min) * 0.5f; }
    constexpr AABB translated(math::Vec2 offset) const { return {min + offset, max + offset}; }
    constexpr bool contains(math::Vec2 p) const
    {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y;
    }
    constexpr bool overlaps(const AABB& other) const
    {
        return min.x <= other.max.x && max.x >= other.min.x && min.y <= other.max.y && max.y >= other.min.y;
    }
};
struct Circle
{
    math::Vec2 center;
    float radius = 0.f;
    constexpr Circle translated(math::Vec2 offset) const { return {center + offset, radius}; }
};
using Shape = std::variant<AABB, Circle>;
constexpr Shape translated(const Shape& shape, math::Vec2 offset)
{
    return std::visit([offset](const auto& s) -> Shape { return s.translated(offset); }, shape);
```

### `zio/physics/World.h`

```cpp
using BodyHandle                                = std::uint32_t;
inline constexpr BodyHandle kInvalidBodyHandle = 0;
enum class BodyType : std::uint8_t
{
    Static,
    Dynamic,
};
struct BodyDesc
{
    BodyType type        = BodyType::Dynamic;
    math::Vec2 position   = math::Vec2::zero();
    math::Vec2 velocity   = math::Vec2::zero();
    Shape shape            = Circle{math::Vec2::zero(), 0.5f};
    float mass             = 1.f;
    float restitution      = 0.f;
    std::uint32_t layer    = 1u;
    std::uint32_t mask     = 0xFFFFFFFFu;
    bool trigger           = false;
};
struct TriggerEvent
{
    BodyHandle trigger = kInvalidBodyHandle;
    BodyHandle other   = kInvalidBodyHandle;
    bool entered       = true;
};
using JointHandle                                = std::uint32_t;
inline constexpr JointHandle kInvalidJointHandle = 0;
enum class JointType : std::uint8_t
{
    Distance,
    Weld,
};
struct JointDesc
{
    JointType type     = JointType::Distance;
    BodyHandle a       = kInvalidBodyHandle;
    BodyHandle b       = kInvalidBodyHandle;
    float length       = -1.f;
    float stiffness    = 1.f;
};
struct Contact
{
    BodyHandle a, b;
    math::Vec2 normal;
    float penetration;
};
class World
{
    World();
    ~World();
    World(const World&)            = delete;
    World& operator=(const World&) = delete;
    static World& instance();
    void setGravity(math::Vec2 gravity);
    math::Vec2 gravity() const;
    BodyHandle createBody(const BodyDesc& desc);
    void destroyBody(BodyHandle handle);
    bool hasBody(BodyHandle handle) const;
    void setPosition(BodyHandle handle, math::Vec2 position);
    math::Vec2 position(BodyHandle handle) const;
    void setVelocity(BodyHandle handle, math::Vec2 velocity);
    math::Vec2 velocity(BodyHandle handle) const;
    void applyImpulse(BodyHandle handle, math::Vec2 impulse);
    void setLayer(BodyHandle handle, std::uint32_t layer, std::uint32_t mask);
    void setTrigger(BodyHandle handle, bool trigger);
    bool isTrigger(BodyHandle handle) const;
    const std::vector<TriggerEvent>& triggerEvents() const;
    std::vector<BodyHandle> overlapping(BodyHandle trigger) const;
    JointHandle createJoint(const JointDesc& desc);
    void destroyJoint(JointHandle handle);
    bool hasJoint(JointHandle handle) const;
    Shape worldShape(BodyHandle handle) const;
    void step(float dt);
    const std::vector<Contact>& contacts() const;
};
```

## Física 3D

Cuerpos rígidos, formas, rayos y articulaciones.

### `zio/physics3d/Shapes3D.h`

```cpp
struct SphereShape
{
    float radius = 0.5f;
};
struct BoxShape
{
    math::Vec3 halfExtents = {0.5f, 0.5f, 0.5f};
};
struct CapsuleShape
{
    float radius     = 0.5f;
    float halfHeight = 0.5f;
};
struct MeshData
{
    std::vector<math::Vec3> triangles;
    math::Vec3 boundsMin = math::Vec3::zero();
    math::Vec3 boundsMax = math::Vec3::zero();
};
struct MeshShape
{
    std::shared_ptr<const MeshData> data;
};
inline MeshShape makeMeshShape(std::vector<math::Vec3> triangles)
{
    auto data = std::make_shared<MeshData>();
    data->triangles.assign(triangles.begin(), triangles.end() - static_cast<std::ptrdiff_t>(triangles.size() % 3));
    if (!data->triangles.empty())
    {
        data->boundsMin = data->triangles.front();
        data->boundsMax = data->triangles.front();
        for (const math::Vec3& v : data->triangles)
        {
            data->boundsMin = {std::min(data->boundsMin.x, v.x), std::min(data->boundsMin.y, v.y),
                               std::min(data->boundsMin.z, v.z)};
            data->boundsMax = {std::max(data->boundsMax.x, v.x), std::max(data->boundsMax.y, v.y),
                               std::max(data->boundsMax.z, v.z)};
        }
    }
    return MeshShape{std::move(data)};
}
using Shape3D = std::variant<SphereShape, BoxShape, CapsuleShape, MeshShape>;
```

### `zio/physics3d/World3D.h`

```cpp
using BodyHandle                                = std::uint32_t;
inline constexpr BodyHandle kInvalidBodyHandle = 0;
enum class BodyType : std::uint8_t
{
    Static,
    Dynamic,
    Kinematic,
};
struct BodyDesc
{
    BodyType type                = BodyType::Dynamic;
    math::Vec3 position          = math::Vec3::zero();
    math::Quaternion rotation    = math::Quaternion::identity();
    math::Vec3 linearVelocity    = math::Vec3::zero();
    math::Vec3 angularVelocity   = math::Vec3::zero();
    Shape3D shape                = SphereShape{0.5f};
    float mass                   = 1.f;
    float restitution            = 0.2f;
    float friction               = 0.5f;
    float linearDamping          = 0.01f;
    float angularDamping         = 0.05f;
    std::uint32_t layer          = 1u;
    std::uint32_t mask           = 0xFFFFFFFFu;
    bool trigger                 = false;
};
struct TriggerEvent
{
    BodyHandle trigger = kInvalidBodyHandle;
    BodyHandle other   = kInvalidBodyHandle;
    bool entered       = true;
};
using JointHandle                              = std::uint32_t;
inline constexpr JointHandle kInvalidJointHandle = 0;
enum class JointType : std::uint8_t
{
    Distance,
    Ball,
    Hinge,
    Fixed,
};
struct JointDesc
{
    JointType type          = JointType::Ball;
    BodyHandle a            = kInvalidBodyHandle;
    BodyHandle b            = kInvalidBodyHandle;
    math::Vec3 worldAnchor  = math::Vec3::zero();
    math::Vec3 worldAxis    = {0.f, 1.f, 0.f};
    float length            = -1.f;
    float frequency         = 0.f;
    float dampingRatio      = 0.7f;
};
struct Contact
{
    BodyHandle a            = kInvalidBodyHandle;
    BodyHandle b            = kInvalidBodyHandle;
    math::Vec3 point        = math::Vec3::zero();
    math::Vec3 normal       = math::Vec3::zero();
    float penetration       = 0.f;
};
struct RayHit
{
    BodyHandle body     = kInvalidBodyHandle;
    float distance      = 0.f;
    math::Vec3 point    = math::Vec3::zero();
    math::Vec3 normal   = math::Vec3::zero();
};
class World3D
{
    World3D();
    ~World3D();
    World3D(const World3D&)            = delete;
    World3D& operator=(const World3D&) = delete;
    static World3D& instance();
    void setGravity(math::Vec3 gravity);
    math::Vec3 gravity() const;
    BodyHandle createBody(const BodyDesc& desc);
    void destroyBody(BodyHandle handle);
    bool hasBody(BodyHandle handle) const;
    void clear();
    void setPosition(BodyHandle handle, math::Vec3 position);
    math::Vec3 position(BodyHandle handle) const;
    void setRotation(BodyHandle handle, math::Quaternion rotation);
    math::Quaternion rotation(BodyHandle handle) const;
    void setLinearVelocity(BodyHandle handle, math::Vec3 velocity);
    math::Vec3 linearVelocity(BodyHandle handle) const;
    void setAngularVelocity(BodyHandle handle, math::Vec3 velocity);
    math::Vec3 angularVelocity(BodyHandle handle) const;
    void applyImpulse(BodyHandle handle, math::Vec3 impulse);
    void applyImpulseAtPoint(BodyHandle handle, math::Vec3 impulse, math::Vec3 worldPoint);
    void applyForce(BodyHandle handle, math::Vec3 force);
    void applyTorque(BodyHandle handle, math::Vec3 torque);
    void setLayer(BodyHandle handle, std::uint32_t layer, std::uint32_t mask);
    void setTrigger(BodyHandle handle, bool trigger);
    bool isTrigger(BodyHandle handle) const;
    const std::vector<TriggerEvent>& triggerEvents() const;
    std::vector<BodyHandle> overlapping(BodyHandle trigger) const;
    JointHandle createJoint(const JointDesc& desc);
    void destroyJoint(JointHandle handle);
    bool hasJoint(JointHandle handle) const;
    void step(float dt);
    const std::vector<Contact>& contacts() const;
    std::optional<RayHit> raycast(math::Vec3 origin, math::Vec3 direction, float maxDistance) const;
};
```

## Audio

Clips, música en streaming, buses y sonido posicional.

### `zio/audio/AudioManager.h`

```cpp
class AudioManager
{
    AudioManager();
    ~AudioManager();
    AudioManager(const AudioManager&)            = delete;
    AudioManager& operator=(const AudioManager&) = delete;
    static AudioManager& instance();
    bool init();
    void shutdown();
    bool isInitialized() const;
    VoiceHandle play(std::shared_ptr<Clip> clip, const PlayParams& params = {});
    VoiceHandle playStream(std::string_view path, const PlayParams& params = {});
    void stop(VoiceHandle voice);
    void setVolume(VoiceHandle voice, float volume);
    void setPitch(VoiceHandle voice, float pitch);
    bool isPlaying(VoiceHandle voice) const;
    void setCategoryVolume(Category category, float volume);
    void setListener(const Listener& listener);
    const Listener& listener() const;
    void setPosition(VoiceHandle voice, const math::Vec3& position);
    BusHandle bus(Category category) const;
    BusHandle createBus(std::string_view name, BusHandle parent = kInvalidBusHandle);
    BusHandle findBus(std::string_view name) const;
    void setBusVolume(BusHandle bus, float volume);
    bool setBusEffect(BusHandle bus, Effect effect, float value);
    void clearBusEffects(BusHandle bus);
    void update();
};
```

### `zio/audio/Clip.h`

```cpp
struct Clip
{
    std::uint32_t channels   = 0;
    std::uint32_t sampleRate = 0;
    std::uint16_t bitsPerSample = 16;
    std::vector<std::uint8_t> pcm;
    std::size_t frameCount() const
    {
        return channels == 0 ? 0 : pcm.size() / (static_cast<std::size_t>(channels) * sizeof(std::int16_t));
    }
};
std::optional<Clip> decodeAudioFile(std::string_view path);
class AudioStream
{
    virtual ~AudioStream() = default;
    static std::unique_ptr<AudioStream> open(std::string_view path);
    virtual std::uint32_t channels() const   = 0;
    virtual std::uint32_t sampleRate() const = 0;
    virtual std::size_t read(std::uint8_t* destination, std::size_t maxFrames) = 0;
    virtual bool rewind()                                                    = 0;
};
using ClipLoadCallback = std::function<void(std::optional<Clip>)>;
void loadClipAsync(std::string path, ClipLoadCallback onLoaded);
```

### `zio/audio/ClipCache.h`

```cpp
using CachedClipLoadCallback = std::function<void(std::shared_ptr<Clip>)>;
class ClipCache
{
    ClipCache();
    ~ClipCache();
    ClipCache(const ClipCache&)            = delete;
    ClipCache& operator=(const ClipCache&) = delete;
    static ClipCache& instance();
    std::shared_ptr<Clip> loadSync(std::string_view path);
    void loadAsync(std::string path, CachedClipLoadCallback onLoaded);
    std::size_t liveCount() const;
};
```

### `zio/audio/Types.h`

```cpp
using VoiceHandle                                   = std::uint32_t;
inline constexpr VoiceHandle kInvalidVoiceHandle = 0;
using BusHandle                                = std::uint32_t;
inline constexpr BusHandle kInvalidBusHandle = 0;
enum class Category : std::uint8_t
{
    Sfx = 0,
    Music,
};
inline constexpr std::size_t kCategoryCount = static_cast<std::size_t>(Category::Music) + 1;
enum class Effect : std::uint8_t
{
    Reverb,
    LowPass,
    HighPass,
};
struct PlayParams
{
    Category category = Category::Sfx;
    BusHandle bus     = kInvalidBusHandle;
    float volume = 1.f;
    float pitch = 1.f;
    bool loop = false;
    bool spatial        = false;
    math::Vec3 position = math::Vec3::zero();
    float minDistance   = 1.f;
    float maxDistance   = 50.f;
};
struct Listener
{
    math::Vec3 position = math::Vec3::zero();
    math::Vec3 forward  = {0.f, 0.f, -1.f};
    math::Vec3 up       = {0.f, 1.f, 0.f};
};
struct SpatialGains
{
    float left  = 1.f;
    float right = 1.f;
};
SpatialGains computeSpatialGains(const Listener& listener, const math::Vec3& emitter, float minDistance,
                                         float maxDistance);
```

## Interfaz

Widgets en árbol, diálogos, menús y paneles acoplables.

### `zio/ui/BatchPainter.h`

```cpp
class BatchPainter final : public Painter
{
    BatchPainter();
    ~BatchPainter() override;
    BatchPainter(const BatchPainter&)            = delete;
    BatchPainter& operator=(const BatchPainter&) = delete;
    bool begin(float viewportWidth, float viewportHeight);
    void setScale(float scale);
    void pushClip(const Rect& rect) override;
    void popClip() override;
    void fillRect(const Rect& rect, Color color) override;
    void fillRoundRect(const Rect& rect, Color color, float radius) override;
    void line(Vec2 from, Vec2 to, Color color, float thickness) override;
    void triangle(Vec2 a, Vec2 b, Vec2 c, Color color) override;
    void image(std::uint32_t texture, const Rect& rect, Color tint) override;
    void text(Font& font, Vec2 topLeft, std::string_view utf8, Color color) override;
};
```

### `zio/ui/Bidi.h`

```cpp
bool hasRightToLeft(std::string_view utf8);
std::string visualOrder(std::string_view utf8);
```

### `zio/ui/ColorPicker.h`

```cpp
struct Hsv
{
    float h = 0.f;
    float s = 0.f;
    float v = 0.f;
};
Hsv toHsv(Color color);
Color fromHsv(Hsv hsv, float alpha = 1.f);
std::string toHex(Color color, bool withAlpha);
bool parseHex(const std::string& text, Color& out);
class PopupPanel final : public Widget
{
    void setAnchor(Vec2 position) { anchor_ = position; }
    void setPadding(float padding) { padding_ = padding; }
    void setOnClose(std::function<void()> callback) { onClose_ = std::move(callback); }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    void onPopupClosed() override;
};
class ColorPicker final : public Widget
{
    ColorPicker();
    void setColor(Color color);
    Color color() const;
    void setAlphaEnabled(bool enabled);
    void setOnChanged(std::function<void(Color)> callback) { onChanged_ = std::move(callback); }
    Hsv hsv() const { return hsv_; }
    Rect squareRect() const;
    Rect hueRect() const;
    Rect alphaRect() const;
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    Cursor cursorAt(Vec2 position) const override;
};
class ColorButton final : public Widget
{
    ColorButton();
    ~ColorButton() override;
    void setColor(Color color) { color_ = color; }
    Color color() const { return color_; }
    void setAlphaEnabled(bool enabled) { alphaEnabled_ = enabled; }
    void setOnChanged(std::function<void(Color)> callback) { onChanged_ = std::move(callback); }
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    Cursor cursorAt(Vec2 position) const override;
};
```

### `zio/ui/Containers.h`

```cpp
class BoxContainer : public Widget
{
    explicit BoxContainer(bool vertical = true) : vertical_(vertical) { setMouseTransparent(true); }
    void setSeparation(float separation) { separation_ = separation; }
    float separation() const;
    void setPadding(Edges padding) { padding_ = padding; }
    const Edges& padding() const { return padding_; }
    bool vertical() const { return vertical_; }
    Vec2 contentMinSize() const override;
    void layout() override;
};
class VBox final : public BoxContainer
{
    VBox() : BoxContainer(true) {}
};
class HBox final : public BoxContainer
{
    HBox() : BoxContainer(false) {}
};
class Panel : public Widget
{
    void setPadding(Edges padding) { padding_ = padding; }
    const Edges& padding() const { return padding_; }
    void setBackground(std::optional<Color> color) { background_ = color; }
    void setBorder(std::optional<Color> color, float thickness = 1.f)
    {
        border_          = color;
        borderThickness_ = thickness;
    }
    void setRadius(float radius) { radius_ = radius; }
    void setTransparent(bool transparent) { transparent_ = transparent; }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
};
class ScrollContainer final : public Widget
{
    explicit ScrollContainer(bool vertical = true, bool horizontal = false);
    Vec2 scroll() const { return scroll_; }
    void setScroll(Vec2 scroll);
    void ensureVisible(const Rect& target);
    Vec2 contentSize() const { return contentSize_; }
    Vec2 contentMinSize() const override { return {0.f, 0.f}; }
    void layout() override;
    void drawForeground(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onMouseScroll(Vec2 position, Vec2 delta, Modifiers modifiers) override;
};
class SplitContainer final : public Widget
{
    explicit SplitContainer(bool vertical = false) : vertical_(vertical) {}
    void setRatio(float ratio) { ratio_ = ratio; }
    float ratio() const { return ratio_; }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    Cursor cursorAt(Vec2 position) const override;
};
class TabContainer final : public Widget
{
    Widget* addPage(std::unique_ptr<Widget> page, std::string title);
    void setCurrent(std::size_t index);
    std::size_t current() const { return current_; }
    void setOnChanged(std::function<void(std::size_t)> callback) { onChanged_ = std::move(callback); }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
};
```

### `zio/ui/Context.h`

```cpp
class Context
{
    Context();
    ~Context();
    Context(const Context&)            = delete;
    Context& operator=(const Context&) = delete;
    Widget& root() { return *root_; }
    const Widget& root() const { return *root_; }
    Theme& theme() { return theme_; }
    const Theme& theme() const { return theme_; }
    void setTheme(const Theme& theme) { theme_ = theme; }
    void setScale(float scale) { scale_ = scale > 0.1f ? scale : 1.f; }
    float scale() const { return scale_; }
    void setSize(Vec2 size) { size_ = size; }
    Vec2 size() const { return size_; }
    void update(float dt);
    void draw(Painter& painter);
    bool mouseMove(Vec2 position);
    bool mouseButton(events::MouseButton button, bool down, Vec2 position, Modifiers modifiers);
    bool mouseScroll(Vec2 position, Vec2 delta, Modifiers modifiers);
    bool key(events::KeyCode code, bool down, bool repeat, Modifiers modifiers);
    bool text(char32_t codepoint);
    Widget* hovered() const { return hovered_; }
    Widget* focused() const { return focused_; }
    void setFocus(Widget* widget);
    bool wantsMouse() const { return hovered_ != nullptr || captured_ != nullptr; }
    bool wantsKeyboard() const { return focused_ != nullptr; }
    Cursor cursor() const { return cursor_; }
    double time() const { return time_; }
    Widget* openPopup(std::unique_ptr<Widget> popup);
    void closePopups();
    void closePopupsAbove(Widget* popup);
    void closePopup(Widget* popup);
    bool hasPopups() const;
    Widget* topPopup() const;
    std::size_t popupCount() const;
    void closeTopPopup();
    Vec2 mousePosition() const { return lastMouse_; }
    bool tooltipVisible() const { return tooltip_ != nullptr; }
    void setClipboardHandlers(std::function<std::string()> getter, std::function<void(const std::string&)> setter);
    std::string clipboard() const;
    void setClipboard(const std::string& text);
};
```

### `zio/ui/Controls.h`

```cpp
class Label : public Widget
{
    std::string accessibleText() const override { return text_; }
    explicit Label(std::string text = {});
    void setText(std::string text) { text_ = std::move(text); }
    const std::string& text() const { return text_; }
    void setColor(std::optional<Color> color) { color_ = color; }
    void setAlign(Align align) { align_ = align; }
    void setBold(bool bold) { bold_ = bold; }
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
};
class Button : public Widget
{
    std::string accessibleText() const override { return text_; }
    explicit Button(std::string text = {});
    void setText(std::string text) { text_ = std::move(text); }
    const std::string& text() const { return text_; }
    void setToggle(bool toggle) { toggle_ = toggle; }
    bool toggled() const { return toggled_; }
    void setToggled(bool toggled) { toggled_ = toggled; }
    void setFlat(bool flat) { flat_ = flat; }
    void setAlignLeft(bool left) { alignLeft_ = left; }
    void setPrimary(bool primary) { primary_ = primary; }
    void setOnClick(std::function<void()> callback) { onClick_ = std::move(callback); }
    void setOnToggled(std::function<void(bool)> callback) { onToggled_ = std::move(callback); }
    void click();
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    Cursor cursorAt(Vec2 position) const override;
};
class CheckBox : public Widget
{
    std::string accessibleText() const override { return text_ + (checked_ ? ", activada" : ", sin marcar"); }
    explicit CheckBox(std::string text = {});
    void setText(std::string text) { text_ = std::move(text); }
    bool checked() const { return checked_; }
    void setChecked(bool checked) { checked_ = checked; }
    void setOnToggled(std::function<void(bool)> callback) { onToggled_ = std::move(callback); }
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    Cursor cursorAt(Vec2 position) const override;
};
class LineEdit : public Widget
{
    bool caretRect(Rect& out) const override;
    std::string accessibleText() const override { return password_ ? placeholder_ : placeholder_ + " " + text_; }
    LineEdit();
    void setText(std::string text);
    const std::string& text() const { return text_; }
    void setPlaceholder(std::string text) { placeholder_ = std::move(text); }
    void setReadOnly(bool readOnly) { readOnly_ = readOnly; }
    void setPassword(bool password) { password_ = password; }
    bool password() const { return password_; }
    void setOnChanged(std::function<void(const std::string&)> callback) { onChanged_ = std::move(callback); }
    void setOnSubmit(std::function<void(const std::string&)> callback) { onSubmit_ = std::move(callback); }
    void setOnFocusLost(std::function<void()> callback) { onFocusLost_ = std::move(callback); }
    void setOnCancel(std::function<void()> callback) { onCancel_ = std::move(callback); }
    std::size_t caret() const { return caret_; }
    bool hasSelection() const { return caret_ != anchor_; }
    std::string selectedText() const;
    void selectAll();
    void moveCaretToEnd();
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onKeyDown(const KeyEvent& event) override;
    bool onChar(char32_t codepoint) override;
    void onFocusChanged(bool focused) override;
    Cursor cursorAt(Vec2 position) const override;
};
class Separator final : public Widget
{
    explicit Separator(bool vertical = false);
    Vec2 contentMinSize() const override { return {1.f, 1.f}; }
    void draw(Painter& painter) override;
};
class ProgressBar final : public Widget
{
    void setValue(float value) { value_ = value < 0.f ? 0.f : (value > 1.f ? 1.f : value); }
    float value() const { return value_; }
    Vec2 contentMinSize() const override { return {0.f, 8.f}; }
    void draw(Painter& painter) override;
};
```

### `zio/ui/Dialog.h`

```cpp
class Dialog final : public Widget
{
    explicit Dialog(std::string title);
    void setContent(std::unique_ptr<Widget> content);
    Button* addButton(std::string text, std::function<void()> onPress, bool primary = false);
    void setWidth(float width) { width_ = width; }
    void setOnCancel(std::function<void()> callback) { onCancel_ = std::move(callback); }
    void setOnConfirm(std::function<void()> callback) { onConfirm_ = std::move(callback); }
    void setOnClosed(std::function<void()> callback) { onClosed_ = std::move(callback); }
    void close();
    void cancel();
    void confirm();
    Rect boxRect() const { return box_; }
    Vec2 contentMinSize() const override { return {0.f, 0.f}; }
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    void onPopupClosed() override;
};
```

### `zio/ui/Dock.h`

```cpp
enum class DockSide : std::uint8_t
{
    Left,
    Right,
    Bottom
};
class PanelFrame final : public Widget
{
    explicit PanelFrame(std::string title);
    const std::string& title() const { return title_; }
    void setContent(std::unique_ptr<Widget> content);
    Widget* content() const { return content_; }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
};
class DockSpace final : public Widget
{
    DockSpace();
    void setCenter(std::unique_ptr<Widget> center);
    Widget* center() const { return centerRaw_; }
    Widget* addPanel(std::string id, std::string title, std::unique_ptr<Widget> content, DockSide side);
    void movePanel(const std::string& id, DockSide side);
    bool hasPanel(const std::string& id) const;
    void showPanel(const std::string& id);
    DockSide sideOf(const std::string& id) const;
    Widget* panelContent(const std::string& id) const;
    std::vector<std::string> panelIds() const;
    void setFractions(float left, float right, float bottom);
    float leftFraction();
    float rightFraction();
    float bottomFraction();
    std::string saveLayout();
    void loadLayout(const std::string& text);
    Vec2 contentMinSize() const override { return {0.f, 0.f}; }
    void layout() override;
};
```

### `zio/ui/EngineHost.h`

```cpp
class EngineHost
{
    explicit EngineHost(Context& context);
    ~EngineHost();
    EngineHost(const EngineHost&)            = delete;
    EngineHost& operator=(const EngineHost&) = delete;
    void frame(float dt);
    void draw();
};
```

### `zio/ui/Fields.h`

```cpp
class NumberEdit final : public Widget
{
    NumberEdit();
    void setValue(double value);
    double value() const { return value_; }
    void setRange(double minimum, double maximum);
    void setStep(double step) { step_ = step; }
    void setDecimals(int decimals) { decimals_ = decimals < 0 ? 0 : decimals; }
    void setLabel(std::string text, std::optional<Color> color = std::nullopt);
    void setOnChanged(std::function<void(double)> callback) { onChanged_ = std::move(callback); }
    bool editing() const { return editing_; }
    std::string formatted() const;
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onKeyDown(const KeyEvent& event) override;
    bool onChar(char32_t codepoint) override;
    Cursor cursorAt(Vec2 position) const override;
};
struct TextSpan
{
    std::size_t from = 0;
    std::size_t to   = 0;
    Color color;
};
struct LineMarker
{
    std::size_t line = 0;
    std::string message;
    bool error = true;
};
using Highlighter = std::function<std::vector<std::vector<TextSpan>>(const std::string&)>;
class TextEdit final : public Widget
{
    TextEdit();
    void setText(std::string text);
    void replaceAll(std::string text);
    const std::string& text() const { return text_; }
    void setReadOnly(bool readOnly) { readOnly_ = readOnly; }
    void setOnChanged(std::function<void(const std::string&)> callback) { onChanged_ = std::move(callback); }
    std::size_t lineCount() const { return lineStarts_.size(); }
    std::size_t caret() const { return caret_; }
    std::size_t caretLine() const { return lineOf(caret_); }
    bool hasSelection() const { return caret_ != anchor_; }
    std::string selectedText() const;
    float scrollY() const { return scrollY_; }
    void selectAll();
    void setCodeMode(bool code) { code_ = code; }
    void setFont(std::shared_ptr<Font> font) { customFont_ = std::move(font); }
    void setHighlighter(Highlighter highlighter);
    void setMarkers(std::vector<LineMarker> markers) { markers_ = std::move(markers); }
    const std::vector<LineMarker>& markers() const { return markers_; }
    void goTo(std::size_t line, std::size_t column = 1);
    void setBreakpoints(std::set<std::size_t> lines) { breakpoints_ = std::move(lines); }
    const std::set<std::size_t>& breakpoints() const { return breakpoints_; }
    void toggleBreakpoint(std::size_t line);
    void setOnBreakpointsChanged(std::function<void()> callback) { onBreakpoints_ = std::move(callback); }
    void setExecutionLine(std::size_t line) { executionLine_ = line; }
    std::size_t executionLine() const { return executionLine_; }
    std::size_t caretColumn() const;
    bool caretRect(Rect& out) const override;
    std::string accessibleText() const override;
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void undo();
    void redo();
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onMouseScroll(Vec2 position, Vec2 delta, Modifiers modifiers) override;
    bool onKeyDown(const KeyEvent& event) override;
    bool onChar(char32_t codepoint) override;
    void onFocusChanged(bool focused) override;
    Cursor cursorAt(Vec2 position) const override;
};
```

### `zio/ui/Font.h`

```cpp
struct Glyph
{
    float u0 = 0.f;
    float v0 = 0.f;
    float u1 = 0.f;
    float v1 = 0.f;
    float width    = 0.f;
    float height   = 0.f;
    float offsetX  = 0.f;
    float offsetY  = 0.f;
    float advance  = 0.f;
};
class Font
{
    virtual ~Font() = default;
    virtual float size() const       = 0;
    virtual float lineHeight() const = 0;
    virtual float ascent() const     = 0;
    virtual float advance(char32_t codepoint) = 0;
    float textWidth(std::string_view utf8);
};
class AtlasFont : public Font
{
    virtual bool glyph(char32_t codepoint, Glyph& out) = 0;
    virtual render::TextureHandle atlasTexture()       = 0;
    virtual void uploadIfDirty()                       = 0;
};
std::shared_ptr<Font> createFixedFont(float sizePx);
std::shared_ptr<AtlasFont> createSystemFont(std::string_view family, float sizePx, bool bold = false);
std::shared_ptr<AtlasFont> createScaledSystemFont(std::string_view family, float sizePx, bool bold, float scale);
```

### `zio/ui/Icon.h`

```cpp
class Icon
{
    ~Icon();
    Icon(const Icon&)            = delete;
    Icon& operator=(const Icon&) = delete;
    static std::shared_ptr<Icon> fromAlpha(const std::uint8_t* alpha, int width, int height);
    std::uint32_t texture() const { return texture_; }
};
```

### `zio/ui/IconGrid.h`

```cpp
struct IconItem
{
    std::string text;
    Color color = Color::white();
    std::string badge;
    bool folder     = false;
    std::shared_ptr<Icon> icon;
    void* userData  = nullptr;
};
class IconGrid final : public Widget
{
    IconGrid();
    void setItems(std::vector<IconItem> items);
    const std::vector<IconItem>& items() const { return items_; }
    void setListMode(bool list) { listMode_ = list; }
    bool listMode() const { return listMode_; }
    int current() const { return current_; }
    std::vector<int> selection() const;
    void select(int index, bool additive = false);
    void clearSelection();
    void setOnSelectionChanged(std::function<void()> callback) { onSelectionChanged_ = std::move(callback); }
    void setOnActivated(std::function<void(int)> callback) { onActivated_ = std::move(callback); }
    void setOnContextMenu(std::function<void(int, Vec2)> callback) { onContextMenu_ = std::move(callback); }
    int columns() const;
    Rect itemRect(int index) const;
    int itemAt(Vec2 position) const;
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onKeyDown(const KeyEvent& event) override;
    void onMouseLeave() override;
};
```

### `zio/ui/Menus.h`

```cpp
struct MenuItem
{
    std::string text;
    std::string shortcut;
    bool separator = false;
    bool enabled   = true;
    bool checkable = false;
    bool checked   = false;
    std::function<void()> action;
    std::vector<MenuItem> submenu;
    static MenuItem item(std::string text, std::function<void()> action = {}, std::string shortcut = {})
    {
        MenuItem m;
        m.text     = tr(std::move(text));
        m.action   = std::move(action);
        m.shortcut = std::move(shortcut);
        return m;
    }
    static MenuItem line()
    {
        MenuItem m;
        m.separator = true;
        return m;
    }
    static MenuItem check(std::string text, bool checked, std::function<void()> action = {})
    {
        MenuItem m;
        m.text      = tr(std::move(text));
        m.checkable = true;
        m.checked   = checked;
        m.action    = std::move(action);
        return m;
    }
    static MenuItem submenuItem(std::string text, std::vector<MenuItem> items)
    {
        MenuItem m;
        m.text    = tr(std::move(text));
        m.submenu = std::move(items);
        return m;
    }
};
class PopupMenu final : public Widget
{
    explicit PopupMenu(std::vector<MenuItem> items);
    void setAnchor(Vec2 position) { anchor_ = position; }
    void setFlipX(float rightEdgeOfParent) { flipX_ = rightEdgeOfParent; }
    void setMinWidth(float width) { minWidth_ = width; }
    void setOnClose(std::function<void()> callback) { onClose_ = std::move(callback); }
    void notifyClosed();
    void onPopupClosed() override { notifyClosed(); }
    int hoveredIndex() const { return hover_; }
    const std::vector<MenuItem>& items() const { return items_; }
    Rect itemRect(std::size_t index) const;
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onKeyDown(const KeyEvent& event) override;
    void onMouseLeave() override;
};
class MenuBar final : public Widget
{
    ~MenuBar() override;
    void addMenu(std::string title, std::function<std::vector<MenuItem>()> builder);
    void addMenu(std::string title, std::vector<MenuItem> items);
    int openIndex() const { return openIndex_; }
    void openMenu(int index);
    Rect titleRect(std::size_t index) const;
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
};
class OptionButton final : public Widget
{
    OptionButton();
    ~OptionButton() override;
    void setItems(std::vector<std::string> items);
    const std::vector<std::string>& items() const { return items_; }
    int selected() const { return selected_; }
    void setSelected(int index);
    void setOnSelected(std::function<void(int)> callback) { onSelected_ = std::move(callback); }
    Vec2 contentMinSize() const override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onKeyDown(const KeyEvent& event) override;
    Cursor cursorAt(Vec2 position) const override;
};
class Tooltip final : public Widget
{
    Tooltip(std::string text, Vec2 position) : text_(std::move(text)), position_(position)
    {
        setMouseTransparent(true);
    }
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
};
```

### `zio/ui/Painter.h`

```cpp
class Painter
{
    virtual ~Painter() = default;
    virtual void pushClip(const Rect& rect) = 0;
    virtual void popClip()                  = 0;
    virtual void fillRect(const Rect& rect, Color color)                          = 0;
    virtual void fillRoundRect(const Rect& rect, Color color, float radius)       = 0;
    virtual void line(Vec2 from, Vec2 to, Color color, float thickness)           = 0;
    virtual void triangle(Vec2 a, Vec2 b, Vec2 c, Color color)                    = 0;
    virtual void text(Font& font, Vec2 topLeft, std::string_view utf8, Color color) = 0;
    virtual void image(std::uint32_t texture, const Rect& rect, Color tint) {}
    void roundRectWithBorder(const Rect& rect, Color fill, Color border, float radius, float thickness)
    {
        fillRoundRect(rect, border, radius);
        const Rect inner = rect.shrink(thickness);
        if (!inner.empty())
            fillRoundRect(inner, fill, (std::max)(0.f, radius - thickness));
    }
};
```

### `zio/ui/Syntax.h`

```cpp
enum class CodeLanguage
{
    Plain,
    Cpp,
    CSharp,
    Lua,
};
struct SyntaxColors
{
    Color keyword  = rgb(0x6cb6ff);
    Color type     = rgb(0x4ec9b0);
    Color number   = rgb(0xd2a8ff);
    Color string   = rgb(0xe5a06c);
    Color comment  = rgb(0x6a9955);
    Color preproc  = rgb(0xc586c0);
    Color function = rgb(0xdcdcaa);
};
struct Diagnostic
{
    std::string file;
    std::size_t line   = 0;
    std::size_t column = 0;
    bool error         = true;
    std::string message;
    std::string code;
};
CodeLanguage languageForExtension(std::string_view extension);
std::vector<std::vector<TextSpan>> highlightCode(std::string_view text, CodeLanguage language,
                                                         const SyntaxColors& colors = {});
std::optional<Diagnostic> parseDiagnostic(std::string_view line);
```

### `zio/ui/Text.h`

```cpp
char32_t decode(std::string_view s, std::size_t& index);
void append(std::string& out, char32_t codepoint);
std::size_t nextBoundary(std::string_view s, std::size_t index);
std::size_t previousBoundary(std::string_view s, std::size_t index);
std::size_t nextWordBoundary(std::string_view s, std::size_t index);
std::size_t previousWordBoundary(std::string_view s, std::size_t index);
bool isWordCharacter(char32_t codepoint);
```

### `zio/ui/Theme.h`

```cpp
struct Theme
{
    std::shared_ptr<Font> font;
    std::shared_ptr<Font> fontBold;
    Color page          = rgb(0x0f1117);
    Color panel         = rgb(0x15171f);
    Color deep          = rgb(0x090a0f);
    Color raised        = rgb(0x1c1f2a);
    Color raisedHover   = rgb(0x262a38);
    Color raisedPressed = rgb(0x30354a);
    Color border        = rgb(0xffffff, 0.06f);
    Color borderStrong  = rgb(0xffffff, 0.12f);
    Color accent        = rgb(0x6366f1);
    Color accentHover   = rgb(0x818cf8);
    Color accentDim     = rgb(0x6366f1, 0.35f);
    Color text          = rgb(0xffffff);
    Color textDim       = rgb(0x9ca3af);
    Color danger        = rgb(0xef4444);
    Color selection     = rgb(0x6366f1, 0.40f);
    float radius          = 5.f;
    float padding         = 8.f;
    float spacing         = 6.f;
    float controlHeight   = 30.f;
    float scrollbarWidth  = 10.f;
    float splitterSize    = 6.f;
    float tabHeight       = 32.f;
    float borderThickness = 1.f;
};
Theme makeZionTheme(std::shared_ptr<Font> font);
```

### `zio/ui/Translate.h`

```cpp
void setTranslations(std::map<std::string, std::string> table);
std::string tr(std::string text);
```

### `zio/ui/Tree.h`

```cpp
class TreeItem
{
    TreeItem()                           = default;
    TreeItem(const TreeItem&)            = delete;
    TreeItem& operator=(const TreeItem&) = delete;
    std::string text;
    std::optional<Color> iconColor;
    std::shared_ptr<Icon> icon;
    bool expanded  = true;
    bool selected  = false;
    void* userData = nullptr;
    TreeItem* parent() const { return parent_; }
    const std::vector<std::unique_ptr<TreeItem>>& children() const { return children_; }
    bool hasChildren() const { return !children_.empty(); }
    TreeItem* add(std::string itemText);
    void clear() { children_.clear(); }
};
class TreeView final : public Widget
{
    TreeView();
    TreeItem* root() { return &root_; }
    TreeItem* current() const { return current_; }
    std::vector<TreeItem*> selection() const;
    void select(TreeItem* item, bool additive = false);
    void clearSelection();
    void setOnSelectionChanged(std::function<void()> callback) { onSelectionChanged_ = std::move(callback); }
    void setOnActivated(std::function<void(TreeItem*)> callback) { onActivated_ = std::move(callback); }
    void setOnContextMenu(std::function<void(TreeItem*, Vec2)> callback) { onContextMenu_ = std::move(callback); }
    float rowHeight() const;
    std::size_t visibleRowCount() const { return rows_.size(); }
    TreeItem* rowItem(std::size_t index) const { return index < rows_.size() ? rows_[index].item : nullptr; }
    Rect rowRect(std::size_t index) const;
    Rect arrowRect(std::size_t index) const;
    void rebuildRows();
    Vec2 contentMinSize() const override;
    void layout() override;
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onKeyDown(const KeyEvent& event) override;
    void onMouseLeave() override;
};
```

### `zio/ui/Types.h`

```cpp
using math::Vec2;
using renderer::Color;
struct Rect
{
    float x = 0.f;
    float y = 0.f;
    float w = 0.f;
    float h = 0.f;
    constexpr float right() const { return x + w; }
    constexpr float bottom() const { return y + h; }
    constexpr Vec2 position() const { return {x, y}; }
    constexpr Vec2 size() const { return {w, h}; }
    constexpr Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    constexpr bool empty() const { return w <= 0.f || h <= 0.f; }
    constexpr bool contains(Vec2 p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
    constexpr Rect shrink(float left, float top, float right_, float bottom_) const
    {
        return {x + left, y + top, w - left - right_, h - top - bottom_};
    }
    constexpr Rect shrink(float amount) const { return shrink(amount, amount, amount, amount); }
    Rect intersect(const Rect& other) const
    {
        const float l = (std::max)(x, other.x);
        const float t = (std::max)(y, other.y);
        const float r = (std::min)(right(), other.right());
        const float b = (std::min)(bottom(), other.bottom());
        return {l, t, (std::max)(0.f, r - l), (std::max)(0.f, b - t)};
    }
    constexpr bool operator==(const Rect&) const = default;
};
struct Edges
{
    float left   = 0.f;
    float top    = 0.f;
    float right  = 0.f;
    float bottom = 0.f;
    static constexpr Edges all(float v) { return {v, v, v, v}; }
    static constexpr Edges symmetric(float horizontal, float vertical) { return {horizontal, vertical, horizontal, vertical}; }
    constexpr float horizontal() const { return left + right; }
    constexpr float vertical() const { return top + bottom; }
};
enum class Align : std::uint8_t
{
    Start,
    Center,
    End
};
enum class Cursor : std::uint8_t
{
    Arrow,
    IBeam,
    ResizeHorizontal,
    ResizeVertical,
    Hand
};
struct Modifiers
{
    bool shift = false;
    bool ctrl  = false;
    bool alt   = false;
};
struct MouseEvent
{
    Vec2 position;
    events::MouseButton button = events::MouseButton::Left;
    Modifiers modifiers;
    int clicks = 1;
};
struct KeyEvent
{
    events::KeyCode code = events::KeyCode::Unknown;
    Modifiers modifiers;
    bool repeat = false;
};
constexpr Color rgb(std::uint32_t hex, float alpha = 1.f)
{
    return {static_cast<float>((hex >> 16) & 0xFF) / 255.f, static_cast<float>((hex >> 8) & 0xFF) / 255.f,
            static_cast<float>(hex & 0xFF) / 255.f, alpha};
```

### `zio/ui/Viewport.h`

```cpp
class ViewportWidget final : public Widget
{
    ViewportWidget();
    Rect viewportRect() const { return rect(); }
    Vec2 localPosition(Vec2 position) const { return {position.x - rect().x, position.y - rect().y}; }
    bool dragging() const { return dragging_; }
    events::MouseButton dragButton() const { return dragButton_; }
    void setBackground(std::optional<Color> color) { background_ = color; }
    void setCursor(Cursor cursor) { cursor_ = cursor; }
    void setOnMouseDown(std::function<void(const MouseEvent&)> callback) { onDown_ = std::move(callback); }
    void setOnMouseUp(std::function<void(const MouseEvent&)> callback) { onUp_ = std::move(callback); }
    void setOnMouseMove(std::function<void(Vec2 position, Vec2 delta)> callback) { onMove_ = std::move(callback); }
    void setOnScroll(std::function<void(Vec2 delta, Modifiers modifiers)> callback) { onScroll_ = std::move(callback); }
    void setOnKey(std::function<bool(const KeyEvent&, bool down)> callback) { onKey_ = std::move(callback); }
    void draw(Painter& painter) override;
    bool onMouseDown(const MouseEvent& event) override;
    bool onMouseUp(const MouseEvent& event) override;
    bool onMouseMove(Vec2 position) override;
    bool onMouseScroll(Vec2 position, Vec2 delta, Modifiers modifiers) override;
    bool onKeyDown(const KeyEvent& event) override;
    bool onKeyUp(const KeyEvent& event) override;
    Cursor cursorAt(Vec2 position) const override;
};
```

### `zio/ui/Widget.h`

```cpp
class Context;
class Widget
{
    Widget();
    virtual ~Widget();
    Widget(const Widget&)            = delete;
    Widget& operator=(const Widget&) = delete;
    Widget* parent() const { return parent_; }
    const std::vector<std::unique_ptr<Widget>>& children() const { return children_; }
    Widget* addChild(std::unique_ptr<Widget> child);
    std::unique_ptr<Widget> removeChild(Widget* child);
    void clearChildren();
    template <typename T, typename... Args>
    T* add(Args&&... args)
    {
        auto child = std::make_unique<T>(std::forward<Args>(args)...);
        T* pointer = child.get();
        addChild(std::move(child));
        return pointer;
    }
    Context* context() const { return context_; }
    const Theme& theme() const;
    void setName(std::string name) { name_ = std::move(name); }
    const std::string& name() const { return name_; }
    void setVisible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }
    void setEnabled(bool enabled) { enabled_ = enabled; }
    bool enabled() const { return enabled_; }
    bool enabledInTree() const;
    void setRect(const Rect& rect) { rect_ = rect; }
    const Rect& rect() const { return rect_; }
    void setMinSize(Vec2 size) { customMin_ = size; }
    Vec2 customMinSize() const { return customMin_; }
    Vec2 minSize() const;
    void setExpand(bool horizontal, bool vertical, float stretch = 1.f)
    {
        expandH_ = horizontal;
        expandV_ = vertical;
        stretch_ = stretch;
    }
    bool expandH() const { return expandH_; }
    bool expandV() const { return expandV_; }
    float stretch() const { return stretch_; }
    void setFocusable(bool focusable) { focusable_ = focusable; }
    bool focusable() const { return focusable_; }
    void setMouseTransparent(bool transparent) { mouseTransparent_ = transparent; }
    bool mouseTransparent() const { return mouseTransparent_; }
    void setClipChildren(bool clip) { clipChildren_ = clip; }
    void setTooltip(std::string text) { tooltip_ = std::move(text); }
    const std::string& tooltip() const { return tooltip_; }
    bool clipChildren() const { return clipChildren_; }
    bool hovered() const { return hovered_; }
    bool focused() const { return focused_; }
    virtual Vec2 contentMinSize() const { return {0.f, 0.f}; }
    virtual void layout() {}
    virtual void update(float dt) { (void)dt; }
    virtual void draw(Painter& painter) { (void)painter; }
    virtual void drawForeground(Painter& painter) { (void)painter; }
    virtual Widget* hitTest(Vec2 point);
    virtual bool onMouseDown(const MouseEvent& event) { (void)event; return false; }
    virtual bool onMouseUp(const MouseEvent& event) { (void)event; return false; }
    virtual bool onMouseMove(Vec2 position) { (void)position; return false; }
    virtual bool onMouseScroll(Vec2 position, Vec2 delta, Modifiers modifiers)
    {
        (void)position;
        (void)delta;
        (void)modifiers;
        return false;
    }
    virtual bool onKeyDown(const KeyEvent& event) { (void)event; return false; }
    virtual bool onKeyUp(const KeyEvent& event) { (void)event; return false; }
    virtual bool onChar(char32_t codepoint) { (void)codepoint; return false; }
    virtual void onMouseEnter() {}
    virtual void onMouseLeave() {}
    virtual void onFocusChanged(bool focused) { (void)focused; }
    virtual void onPopupClosed() {}
    virtual bool caretRect(Rect& out) const { (void)out; return false; }
    virtual std::string accessibleText() const { return {}; }
    virtual Cursor cursorAt(Vec2 position) const { (void)position; return Cursor::Arrow; }
    void layoutTree();
    void updateTree(float dt);
    void drawTree(Painter& painter);
    Font& font() const;
};
```

## Scripts

Clase base de los scripts y compilación de C++ y C#.

### `zio/scripting/DotNet.h`

```cpp
class DotNetRuntime
{
    static DotNetRuntime& instance();
    static bool embeddedBridgeAvailable();
    bool start(const std::filesystem::path& workDir, std::string* error = nullptr);
    bool running() const;
    bool loadScripts(const std::filesystem::path& scriptsDll, std::string* error = nullptr);
    std::vector<std::string> scriptNames() const;
    unsigned generation() const;
    std::filesystem::path bridgePath() const;
    static bool dotnetSdkAvailable();
    static bool buildScripts(const std::filesystem::path& projectDir, const std::function<void(const std::string&)>& onLine,
                             std::string* error = nullptr, bool debug = false);
    static std::filesystem::path scriptsDllPath(const std::filesystem::path& projectDir);
    static bool installSdk(std::string* error = nullptr);
    static void prepareProject(const std::filesystem::path& projectDir);
    static std::vector<std::string> takeLog();
    static std::string takeSceneRequest();
    int createScript(const std::string& name);
    void startScript(int handle, void* node);
    void updateScript(int handle, float dt);
    void destroyScript(int handle);
};
```

### `zio/scripting/Language.h`

```cpp
class ScriptLanguage
{
    virtual ~ScriptLanguage() = default;
    virtual std::string id() const                                         = 0;
    virtual std::string displayName() const                                = 0;
    virtual std::vector<std::string> sourceExtensions() const              = 0;
    virtual std::string newFileExtension() const                           = 0;
    virtual std::string sourceTemplate(const std::string& className) const = 0;
    virtual bool toolsAvailable(std::string* problem) const { return true; }
    virtual bool installTools(std::string* error) { return false; }
    virtual std::filesystem::path outputPath(const std::filesystem::path& projectDir) const = 0;
    virtual void prepareProject(const std::filesystem::path& projectDir) {}
    virtual bool build(const std::filesystem::path& projectDir, const std::function<void(const std::string&)>& onLine,
                       std::string* error)                                                  = 0;
    virtual bool load(const std::filesystem::path& projectDir, std::string* error)          = 0;
    virtual void unload() {}
    virtual std::vector<std::string> loadedNames() const { return {}; }
    bool ownsExtension(const std::string& extension) const;
    bool hasSources(const std::filesystem::path& projectDir) const;
    bool needsBuild(const std::filesystem::path& projectDir) const;
    std::filesystem::file_time_type newestSource(const std::filesystem::path& projectDir) const;
};
class Languages
{
    static Languages& instance();
    static void registerBuiltin();
    Languages()                            = default;
    Languages(const Languages&)            = delete;
    Languages& operator=(const Languages&) = delete;
    ScriptLanguage* add(std::unique_ptr<ScriptLanguage> language);
    const std::vector<std::unique_ptr<ScriptLanguage>>& all() const { return languages_; }
    ScriptLanguage* forExtension(const std::string& extension) const;
    bool isScriptExtension(const std::string& extension) const;
};
```

### `zio/scripting/Lua.h`

```cpp
struct LuaFrame
{
    std::string function;
    std::filesystem::path file;
    std::size_t line = 0;
};
struct LuaVariable
{
    std::string name;
    std::string value;
    int depth = 0;
};
using LuaInspect  = std::function<void(std::vector<LuaFrame>&, std::vector<LuaVariable>&)>;
using LuaLineHook = std::function<void(const std::filesystem::path& file, std::size_t line, int depth, const LuaInspect& inspect)>;
class LuaRuntime
{
    void setLineHook(LuaLineHook hook);
    static LuaRuntime& instance();
    static std::filesystem::path bundlePath(const std::filesystem::path& projectDir);
    static bool buildScripts(const std::filesystem::path& projectDir, const std::function<void(const std::string&)>& onLine,
                             std::string* error = nullptr);
    bool loadScripts(const std::filesystem::path& bundle, std::string* error = nullptr);
    void unload();
    std::vector<std::string> scriptNames() const;
};
```

### `zio/scripting/NativeScripts.h`

```cpp
class NativeScripts
{
    static NativeScripts& instance();
    static bool toolchainAvailable(std::string* problem = nullptr);
    static bool installToolchain(std::string* error = nullptr);
    static std::filesystem::path debugDllPath(const std::filesystem::path& projectDir);
    static std::filesystem::path scriptsDllPath(const std::filesystem::path& projectDir);
    static void prepareProject(const std::filesystem::path& projectDir);
    static bool buildScripts(const std::filesystem::path& projectDir, const std::function<void(const std::string&)>& onLine,
                             std::string* error = nullptr, const std::string& hostExecutable = {},
                             std::filesystem::path* outputDll = nullptr, bool debug = false);
    bool load(const std::filesystem::path& scriptsDll, std::string* error = nullptr);
    void unload();
    std::vector<std::string> scriptNames() const;
    bool loaded() const;
};
```

### `zio/scripting/Script.h`

```cpp
class Node3D;
}
{
class Script
{
    virtual ~Script();
    virtual void onStart() {}
    virtual void onUpdate(float dt) {}
    virtual void onDestroy() {}
    scene3d::Node3D& node() const { return *node_; }
    bool attached() const { return node_ != nullptr; }
};
using ScriptFactory = std::function<std::unique_ptr<Script>()>;
class Registry
{
    static Registry& instance();
    bool add(const std::string& name, ScriptFactory factory);
    bool remove(const std::string& name);
    void beginRecording();
    std::vector<std::string> endRecording();
    bool inUse(const std::vector<std::string>& names) const;
    void forget(const Script* script);
    bool has(const std::string& name) const;
    std::unique_ptr<Script> create(const std::string& name) const;
    std::vector<std::string> names() const;
    using NamesProvider  = std::function<std::vector<std::string>()>;
    using CreateProvider = std::function<std::unique_ptr<Script>(const std::string&)>;
    void setProvider(const std::string& key, NamesProvider names, CreateProvider create);
    void removeProvider(const std::string& key);
    void notifyChanged() { ++version_; }
    unsigned version() const { return version_; }
};
}
    {                                                                                                               \
    const bool zioScriptRegistered_##ClassName = ::zio::scripting::Registry::instance().add(                        \
```

## Recursos

Cargar, guardar y comparar imágenes.

### `zio/assets/Compare.h`

```cpp
struct ImageDiff
{
    bool comparable       = false;
    std::size_t different = 0;
    std::size_t total     = 0;
    int maxDelta          = 0;
    Image highlight;
    double ratio() const { return total ? static_cast<double>(different) / static_cast<double>(total) : 1.0; }
};
ImageDiff compareImages(const Image& expected, const Image& actual, int channelTolerance = 0);
```

### `zio/assets/Image.h`

```cpp
struct Image
{
    std::uint32_t width  = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> pixelsRgba8;
};
std::optional<Image> decodeImageFile(std::string_view path);
std::optional<Image> decodeImageMemory(const std::uint8_t* data, std::size_t size);
using ImageLoadCallback = std::function<void(std::optional<Image>)>;
void loadImageAsync(std::string path, ImageLoadCallback onLoaded);
```

### `zio/assets/Png.h`

```cpp
std::vector<std::uint8_t> encodePng(const Image& image);
bool savePng(const Image& image, const std::string& path);
```

## Paquetes

Cifrado, firma, partes, parches y autores de confianza.

### `zio/pack/Package.h`

```cpp
enum class Protection : std::uint8_t
{
    KeyFile  = 0,
    Password = 1,
    Embedded = 2,
};
struct PackageInfo
{
    std::string name;
    std::string author;
    std::string version = "1.0.0";
    std::string description;
    std::string copyright;
    std::string website;
    std::string license;
    std::string id;
    std::string engineVersion;
    std::string entryScene;
    std::string executable;
    std::uint64_t createdUnix = 0;
    bool allowImport          = false;
};
using Key32 = std::array<std::uint8_t, 32>;
struct SigningKey
{
    std::array<std::uint8_t, 64> secret{};
    Key32 publicKey{};
};
struct WriteOptions
{
    Protection protection = Protection::Password;
    std::string password;
    Key32 key{};
    std::optional<SigningKey> signer;
    std::uint32_t argonMemoryKiB = 262144;
    std::uint32_t argonPasses    = 3;
};
struct FileEntry
{
    std::filesystem::path file;
    std::string archivePath;
};
struct PackageHeader
{
    PackageInfo info;
    Protection protection = Protection::Password;
    bool signedPackage    = false;
    Key32 publicKey{};
    std::uint32_t argonMemoryKiB = 0;
    std::uint32_t argonPasses    = 0;
    std::uint64_t plainSize      = 0;
};
struct OpenCredentials
{
    std::string password;
    std::optional<Key32> key;
};
void randomBytes(void* data, std::size_t size);
std::string newPackageId();
std::string fingerprint(const Key32& publicKey);
SigningKey generateSigningKey();
SigningKey signingKeyFromSeed(const Key32& seed);
std::string keyToText(const Key32& key);
std::optional<Key32> keyFromText(const std::string& text);
Key32 generateKey();
bool isSafeArchivePath(const std::string& path);
bool writePackage(const std::vector<FileEntry>& files, const std::filesystem::path& output, const PackageInfo& info,
                          const WriteOptions& options, std::string* error = nullptr);
bool readHeader(const std::filesystem::path& package, PackageHeader& header, std::string* error = nullptr);
bool verifySignature(const std::filesystem::path& package, std::string* error = nullptr);
bool extractPackage(const std::filesystem::path& package, const std::filesystem::path& destination,
                            const OpenCredentials& credentials, PackageHeader* header = nullptr, std::string* error = nullptr);
```

### `zio/pack/Patch.h`

```cpp
inline constexpr const char* kPatchList = "zio.patch";
using Manifest = std::map<std::string, std::string>;
struct PatchSet
{
    std::vector<FileEntry> changed;
    std::vector<std::string> removed;
};
std::vector<std::filesystem::path> packageParts(const std::filesystem::path& package);
bool packageExists(const std::filesystem::path& package);
void removePackage(const std::filesystem::path& package);
bool splitPackage(const std::filesystem::path& package, std::uint64_t partBytes, std::string* error = nullptr);
std::string hashFile(const std::filesystem::path& file);
Manifest buildManifest(const std::vector<FileEntry>& files);
bool writeManifest(const std::filesystem::path& file, const Manifest& manifest, const std::string& id);
bool readManifest(const std::filesystem::path& file, Manifest& manifest, std::string& id);
PatchSet diffFiles(const std::vector<FileEntry>& files, const Manifest& base);
bool checkCredentials(const std::filesystem::path& package, const OpenCredentials& credentials,
                              std::string* error = nullptr);
bool applyPatch(const std::filesystem::path& base, const std::filesystem::path& patch,
                        const std::filesystem::path& destination, const OpenCredentials& credentials,
                        std::string* error = nullptr);
```

### `zio/pack/TrustList.h`

```cpp
enum class AuthorTrust
{
    Unknown,
    Trusted,
    Mismatch,
};
struct TrustedAuthor
{
    std::string fingerprint;
    std::string name;
};
std::filesystem::path defaultTrustFile();
std::vector<TrustedAuthor> readTrustedAuthors(const std::filesystem::path& file);
AuthorTrust checkAuthor(const std::filesystem::path& file, const std::string& fingerprint, const std::string& name);
bool trustAuthor(const std::filesystem::path& file, const std::string& fingerprint, const std::string& name);
bool forgetAuthor(const std::filesystem::path& file, const std::string& fingerprint);
```

## Red

Cliente y servidor por TCP con mensajes.

### `zio/net/Network.h`

```cpp
using PeerId = std::uint32_t;
inline constexpr std::size_t kDefaultMaxMessageBytes = 16 * 1024 * 1024;
enum class EventType
{
    Connected,
    Message,
    Disconnected,
};
struct Event
{
    EventType type = EventType::Message;
    PeerId peer    = 0;
    std::vector<std::uint8_t> data;
    std::string text() const { return std::string(data.begin(), data.end()); }
};
class Connection
{
    Connection();
    ~Connection();
    Connection(const Connection&)            = delete;
    Connection& operator=(const Connection&) = delete;
    bool listen(std::uint16_t port, std::string* error = nullptr);
    bool connect(const std::string& host, std::uint16_t port, std::string* error = nullptr);
    void close();
    bool listening() const;
    bool connected() const;
    std::uint16_t port() const;
    std::vector<PeerId> peers() const;
    void setMaxMessageBytes(std::size_t bytes);
    bool send(PeerId peer, const void* data, std::size_t size);
    bool send(PeerId peer, std::string_view text) { return send(peer, text.data(), text.size()); }
    void broadcast(const void* data, std::size_t size, PeerId except = 0);
    void broadcast(std::string_view text, PeerId except = 0) { broadcast(text.data(), text.size(), except); }
    void disconnect(PeerId peer);
    std::vector<Event> poll();
};
```

## Tareas

Trabajo en segundo plano con aviso al hilo principal.

### `zio/jobs/JobSystem.h`

```cpp
class JobSystem
{
    explicit JobSystem(unsigned threadCount = std::thread::hardware_concurrency());
    ~JobSystem();
    JobSystem(const JobSystem&)            = delete;
    JobSystem& operator=(const JobSystem&) = delete;
    static JobSystem& instance();
    void enqueue(std::function<void()> task, std::function<void()> done);
    void pumpMainThread();
    std::size_t pendingCompletions() const;
    std::size_t queuedTasks() const;
    unsigned workerCount() const;
    void shutdown();
};
template <typename F, typename Done>
void run(JobSystem& jobs, F work, Done done)
{
    using Result = std::invoke_result_t<F>;
    if constexpr (std::is_void_v<Result>)
    {
        jobs.enqueue(std::move(work), std::move(done));
    }
    else
    {
        auto result = std::make_shared<std::optional<Result>>();
        jobs.enqueue([result, work = std::move(work)]() mutable { result->emplace(work()); },
                      [result, done = std::move(done)]() mutable { done(std::move(**result)); });
    }
}
template <typename F, typename Done>
void run(F work, Done done)
{
    run(JobSystem::instance(), std::move(work), std::move(done));
}
template <typename T>
void whenAll(JobSystem& jobs, std::vector<std::function<T()>> works,
             std::function<void(std::vector<std::optional<T>>)> done)
{
    if (works.empty())
    {
        done({});
        return;
    }
    auto results   = std::make_shared<std::vector<std::optional<T>>>(works.size());
    auto remaining = std::make_shared<std::size_t>(works.size());
    for (std::size_t i = 0; i < works.size(); ++i)
    {
        jobs.enqueue(
            [results, i, work = std::move(works[i])]() mutable
            {
                try
                {
                    (*results)[i].emplace(work());
                }
                catch (const std::exception& e)
                {
                    std::fprintf(stderr, "[zio::jobs] whenAll() work item %zu threw: %s\n", i, e.what());
                }
                catch (...)
                {
                    std::fprintf(stderr, "[zio::jobs] whenAll() work item %zu threw a non-std::exception\n", i);
                }
            },
            [results, remaining, done]() mutable
            {
                if (--*remaining == 0)
                    done(std::move(*results));
            });
    }
}
template <typename T>
void whenAll(std::vector<std::function<T()>> works, std::function<void(std::vector<std::optional<T>>)> done)
{
    whenAll(JobSystem::instance(), std::move(works), std::move(done));
}
template <typename T>
void whenAllWithProgress(JobSystem& jobs, std::vector<std::function<T()>> works,
                          std::function<void(std::size_t completed, std::size_t total)> onProgress,
                          std::function<void(std::vector<std::optional<T>>)> done)
{
    const std::size_t total = works.size();
    if (total == 0)
    {
        done({});
        return;
    }
    auto results   = std::make_shared<std::vector<std::optional<T>>>(total);
    auto remaining = std::make_shared<std::size_t>(total);
    auto completed = std::make_shared<std::size_t>(0);
    for (std::size_t i = 0; i < total; ++i)
    {
        jobs.enqueue(
            [results, i, work = std::move(works[i])]() mutable
            {
                try
                {
                    (*results)[i].emplace(work());
                }
                catch (const std::exception& e)
                {
                    std::fprintf(stderr, "[zio::jobs] whenAllWithProgress() work item %zu threw: %s\n", i, e.what());
                }
                catch (...)
                {
                    std::fprintf(stderr, "[zio::jobs] whenAllWithProgress() work item %zu threw a non-std::exception\n",
                                 i);
                }
            },
            [results, remaining, completed, total, onProgress, done]() mutable
            {
                onProgress(++(*completed), total);
                if (--*remaining == 0)
                    done(std::move(*results));
            });
    }
}
template <typename T>
void whenAllWithProgress(std::vector<std::function<T()>> works,
                          std::function<void(std::size_t completed, std::size_t total)> onProgress,
                          std::function<void(std::vector<std::optional<T>>)> done)
{
    whenAllWithProgress(JobSystem::instance(), std::move(works), std::move(onProgress), std::move(done));
```

## Preferencias

Valores guardados en disco.

### `zio/prefs/Prefs.h`

```cpp
class Prefs
{
    explicit Prefs(std::filesystem::path filePath);
    ~Prefs();
    Prefs(const Prefs&)            = delete;
    Prefs& operator=(const Prefs&) = delete;
    static Prefs& instance();
    bool getBool(std::string_view key, bool defaultValue = false) const;
    void setBool(std::string_view key, bool value);
    int32_t getInt(std::string_view key, int32_t defaultValue = 0) const;
    void setInt(std::string_view key, int32_t value);
    int64_t getLargeInt(std::string_view key, int64_t defaultValue = 0) const;
    void setLargeInt(std::string_view key, int64_t value);
    float getFloat(std::string_view key, float defaultValue = 0.f) const;
    void setFloat(std::string_view key, float value);
    double getDouble(std::string_view key, double defaultValue = 0.0) const;
    void setDouble(std::string_view key, double value);
    std::string getString(std::string_view key, std::string_view defaultValue = {}) const;
    void setString(std::string_view key, std::string_view value);
    bool has(std::string_view key) const;
    void remove(std::string_view key);
    void clear();
    bool flush();
};
```
