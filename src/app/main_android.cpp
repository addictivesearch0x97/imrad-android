// Android front end for the ImRAD editor.
//
// This file is the Android equivalent of the desktop main(): it owns the
// activity lifecycle, the EGL surface and the input pumping. All editor logic
// comes from the shared core (see editor_core.h / src/imrad.cpp).
//
// Based on Dear ImGui's official Android example
// (examples/example_android_opengl3) which is Apache-2.0 / MIT.

#include <android/log.h>
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/input.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <jni.h>

#include <imgui.h>
#include <imgui_internal.h> // GetTopMostAndVisiblePopupModal
#include <backends/imgui_impl_android.h>
#include <backends/imgui_impl_opengl3.h>

#include <string>
#include <cmath>
#include <cfloat>
#include <mutex>
#include <vector>

#include "utils.h"
#include "platform.h"
#include "imrad.h"
#include "editor_core.h"

#define LOG_TAG "ImRAD"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// --- GL context ------------------------------------------------------------
static EGLDisplay g_EglDisplay = EGL_NO_DISPLAY;
static EGLSurface g_EglSurface = EGL_NO_SURFACE;
static EGLContext g_EglContext = EGL_NO_CONTEXT;
static EGLConfig  g_EglConfig;
static struct android_app* g_App = nullptr;
static bool g_Initialized = false;
static std::string g_IniFilename;

// --- Display state fed by the Java activity ---------------------------------
float g_AndroidDpi = 160.f;
float g_AndroidContentScale = 1.f;
static int g_StatusBarHeight = 0;
static int g_NavBarHeight = 0;
static int g_KbdHeight = 0;
static int g_RotAngle = 0;
static int g_ImeType = 0;
static ImGuiID g_longPressID = 0;
static JNIEnv* g_javaEnv = nullptr;
static jclass g_nativeActivityClazz = nullptr;
static bool g_backPressed = false;
static std::mutex g_JniInputMutex;
static std::vector<unsigned int> g_PendingChars;
static std::vector<ImGuiKey> g_PendingKeys;

// --- Touch & Multi-touch Gesture State --------------------------------------
struct TouchGestureState
{
    bool fingerDown = false;
    bool movedTooFar = false;
    bool longPressFired = false;
    bool twoFingerActive = false;
    bool twoFingerCanvasGesture = false;
    int clearHoverFrames = 0;
    double downTime = 0.0;
    ImVec2 downPos{ 0.f, 0.f };
    ImVec2 lastPos{ 0.f, 0.f };
    ImVec2 prevMid{ 0.f, 0.f };
    float prevSpan = 0.f;
};
static TouchGestureState g_Touch;

void SetAndroidApp(struct android_app* app);
void UpdateScreenRect();

// ---------------------------------------------------------------------------
// JNI callbacks invoked by MainActivity.java (run on Android UI thread!)
// ---------------------------------------------------------------------------

extern "C" JNIEXPORT void JNICALL
Java_com_example_imrad_MainActivity_OnGlobalLayout(JNIEnv*, jobject, jint statusBarHeight,
                                                   jint navBarHeight, jint kbdHeight)
{
    g_StatusBarHeight = statusBarHeight;
    g_NavBarHeight = navBarHeight;
    g_KbdHeight = kbdHeight;
    float dp = ImRad::GetUserData().dpiScale > 0.f ? ImRad::GetUserData().dpiScale : 1.f;
    bool kbdShown = (float)kbdHeight / dp > 80.f;
    if (!kbdShown)
        g_ImeType = 0;
    UpdateScreenRect();
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_imrad_MainActivity_OnScreenRotation(JNIEnv*, jobject, jint angle)
{
    g_RotAngle = angle;
    UpdateScreenRect();
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_imrad_MainActivity_OnInputCharacter(JNIEnv*, jobject, jint ch)
{
    std::lock_guard<std::mutex> lk(g_JniInputMutex);
    g_PendingChars.push_back((unsigned int)ch);
}

extern "C" JNIEXPORT void JNICALL
Java_com_example_imrad_MainActivity_OnSpecialKey(JNIEnv*, jobject, jint code)
{
    if (code == 4) // AKEYCODE_BACK
    {
        g_backPressed = true;
        std::lock_guard<std::mutex> lk(g_JniInputMutex);
        g_PendingKeys.push_back(ImGuiKey_AppBack);
        return;
    }

    ImGuiKey key = ImGuiKey_AppForward;
    switch (code)
    {
    case 67:  // AKEYCODE_DEL (Backspace)
        key = ImGuiKey_Backspace;
        break;
    case 112: // AKEYCODE_FORWARD_DEL
        key = ImGuiKey_Delete;
        break;
    case 66:  // AKEYCODE_ENTER
    case 160: // AKEYCODE_NUMPAD_ENTER
        key = ImGuiKey_Enter;
        break;
    case 61:  // AKEYCODE_TAB
        key = ImGuiKey_Tab;
        break;
    default:
        key = ImGuiKey_AppForward;
        break;
    }
    std::lock_guard<std::mutex> lk(g_JniInputMutex);
    g_PendingKeys.push_back(key);
}

// Back button: close the topmost popup/panel, otherwise ask the editor to shut down.
extern "C" JNIEXPORT void JNICALL
Java_com_example_imrad_MainActivity_OnBackPressed(JNIEnv*, jobject)
{
    g_backPressed = true;
}

// ---------------------------------------------------------------------------
// EGL / lifecycle
// ---------------------------------------------------------------------------

void UpdateScreenRect()
{
    ImRad::GetUserData().kbdHeight = g_KbdHeight;
    switch (g_RotAngle) {
        case 0:
        case 180:
            ImRad::GetUserData().displayOffsetMin = { 0, (float)g_StatusBarHeight };
            ImRad::GetUserData().displayOffsetMax = { 0, (float)g_NavBarHeight };
            break;
        case 90:
            ImRad::GetUserData().displayOffsetMin = { 0, (float)g_StatusBarHeight };
            ImRad::GetUserData().displayOffsetMax = { (float)g_NavBarHeight, 0 };
            break;
        case 270:
            ImRad::GetUserData().displayOffsetMin = { (float)g_NavBarHeight, (float)g_StatusBarHeight };
            ImRad::GetUserData().displayOffsetMax = { 0, 0 };
            break;
        default:
            break;
    }
}

static std::string g_ClipboardCache;
static const char* Android_GetClipboardText(ImGuiContext*)
{
    g_ClipboardCache = GetAndroidClipboardText();
    return g_ClipboardCache.c_str();
}

static void Android_SetClipboardText(ImGuiContext*, const char* text)
{
    g_ClipboardCache = text ? text : "";
    SetAndroidClipboardText(g_ClipboardCache);
}

static int ShowSoftKeyboardInput(int mode)
{
    if (!g_javaEnv || !g_nativeActivityClazz || !g_App || !g_App->activity)
        return -1;
    jmethodID method_id = g_javaEnv->GetMethodID(g_nativeActivityClazz, "showSoftInput", "(I)V");
    if (method_id == nullptr)
        return -4;
    g_javaEnv->CallVoidMethod(g_App->activity->clazz, method_id, mode);
    return 0;
}

static void PerformHapticFeedback(int kind)
{
    if (!g_javaEnv || !g_nativeActivityClazz || !g_App || !g_App->activity)
        return;
    jmethodID method_id = g_javaEnv->GetMethodID(g_nativeActivityClazz, "performHapticFeedback", "(I)V");
    if (!method_id)
        return;
    g_javaEnv->CallVoidMethod(g_App->activity->clazz, method_id, kind);
}

static void GetDisplayInfo()
{
    if (!g_javaEnv || !g_nativeActivityClazz || !g_App || !g_App->activity)
        return;

    jmethodID method_id = g_javaEnv->GetMethodID(g_nativeActivityClazz, "getDpi", "()I");
    if (method_id) {
        jint dpi = g_javaEnv->CallIntMethod(g_App->activity->clazz, method_id);
        g_AndroidDpi = (float)dpi;
        ImRad::GetUserData().dpiScale = (float)dpi / 140.f;
        // Round dpiScale otherwise when using box sizers floating point errors in imgui
        // accumulate and cause the window contentRegionRect to grow continuously.
        ImRad::GetUserData().dpiScale =
            (float)std::round(1000 * ImRad::GetUserData().dpiScale) / 1000.f;
        g_AndroidContentScale = ImRad::GetUserData().dpiScale;
        ImGui::GetStyle().FontScaleDpi = ImRad::GetUserData().dpiScale;
    }

    method_id = g_javaEnv->GetMethodID(g_nativeActivityClazz, "getRotation", "()I");
    if (method_id) {
        g_RotAngle = g_javaEnv->CallIntMethod(g_App->activity->clazz, method_id);
        UpdateScreenRect();
    }
}

static void PlatformInit(struct android_app* app)
{
    g_App = app;
    ANativeWindow_acquire(app->window);

    if (g_EglDisplay == EGL_NO_DISPLAY)
    {
        g_EglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (g_EglDisplay == EGL_NO_DISPLAY)
            LOGE("eglGetDisplay() returned EGL_NO_DISPLAY");
        if (eglInitialize(g_EglDisplay, nullptr, nullptr) != EGL_TRUE)
            LOGE("eglInitialize() returned with an error");

        const EGLint egl_attributes[] = {
            EGL_BLUE_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_RED_SIZE, 8,
            EGL_DEPTH_SIZE, 24, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_NONE };
        EGLint num_configs = 0;
        if (eglChooseConfig(g_EglDisplay, egl_attributes, nullptr, 0, &num_configs) != EGL_TRUE)
            LOGE("eglChooseConfig() returned with an error");
        if (num_configs == 0)
            LOGE("eglChooseConfig() returned 0 matching config");
        eglChooseConfig(g_EglDisplay, egl_attributes, &g_EglConfig, 1, &num_configs);
        EGLint egl_format;
        eglGetConfigAttrib(g_EglDisplay, g_EglConfig, EGL_NATIVE_VISUAL_ID, &egl_format);
        ANativeWindow_setBuffersGeometry(app->window, 0, 0, egl_format);
    }
    if (g_EglContext == EGL_NO_CONTEXT)
    {
        const EGLint egl_context_attributes[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        g_EglContext = eglCreateContext(g_EglDisplay, g_EglConfig, EGL_NO_CONTEXT,
                                        egl_context_attributes);
        if (g_EglContext == EGL_NO_CONTEXT)
            LOGE("eglCreateContext() returned EGL_NO_CONTEXT");
    }
    if (g_EglSurface == EGL_NO_SURFACE)
    {
        g_EglSurface = eglCreateWindowSurface(g_EglDisplay, g_EglConfig, app->window, nullptr);
        eglMakeCurrent(g_EglDisplay, g_EglSurface, g_EglSurface, g_EglContext);
    }

    if (!g_Initialized)
    {
        g_Initialized = true;

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();

        // JNI plumbing for the soft keyboard, haptics, storage paths and display metrics.
        JavaVM* java_vm = app->activity->vm;
        if (java_vm->AttachCurrentThread(&g_javaEnv, nullptr) != JNI_OK)
        {
            LOGE("JNI AttachCurrentThread failed");
            g_javaEnv = nullptr;
        }
        if (g_javaEnv)
        {
            jclass clazz = g_javaEnv->GetObjectClass(app->activity->clazz);
            if (clazz)
            {
                g_nativeActivityClazz = (jclass)g_javaEnv->NewGlobalRef(clazz);
                g_javaEnv->DeleteLocalRef(clazz);
            }
            if (!g_nativeActivityClazz)
                LOGE("JNI class lookup failed");
        }

        // Unpacks assets (style, template) into Android/data/<pkg>/files and
        // sets rootPath/GetUserPath().
        SetAndroidApp(app);
        InitPlatform();
        rootPath = GetRootPath();

        // Keep imgui.ini in Android/data/<pkg>/files alongside unpacked assets.
        // g_IniFilename must outlive the ImGui context.
        g_IniFilename = rootPath + "/imgui.ini";
        io.IniFilename = g_IniFilename.c_str();
        io.ConfigWindowsMoveFromTitleBarOnly = true;

        ImGui_ImplAndroid_Init(app->window);
        ImGui_ImplOpenGL3_Init("#version 300 es");

        ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
        platform_io.Platform_GetClipboardTextFn = Android_GetClipboardText;
        platform_io.Platform_SetClipboardTextFn = Android_SetClipboardText;

        // DPI must be known before the style (and its fonts) is loaded, so the
        // display info is queried first. InitPlatform() has already set the
        // asset manager root, which is why this can happen after it.
        GetDisplayInfo();
        io.MouseDragThreshold *= ImRad::GetUserData().dpiScale;

        InitEditorCore();
        // InitEditorCore() ran before the window existed; reload the style now
        // that the device DPI is known so fonts are rasterized at the correct
        // size.
        reloadStyle = true;
    }
}

// Called during app switching so resources can be released without losing state.
static void FreeMem()
{
    if (g_EglSurface != EGL_NO_SURFACE)
    {
        eglMakeCurrent(g_EglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroySurface(g_EglDisplay, g_EglSurface);
        g_EglSurface = EGL_NO_SURFACE;
    }
}

static void PlatformShutdown()
{
    if (!g_Initialized)
        return;

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    EditorShutdown();
    ImGui::DestroyContext();

    if (g_EglDisplay != EGL_NO_DISPLAY)
    {
        eglMakeCurrent(g_EglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_EglContext != EGL_NO_CONTEXT)
            eglDestroyContext(g_EglDisplay, g_EglContext);
        if (g_EglSurface != EGL_NO_SURFACE)
            eglDestroySurface(g_EglDisplay, g_EglSurface);
        eglTerminate(g_EglDisplay);
    }
    g_EglDisplay = EGL_NO_DISPLAY;
    g_EglContext = EGL_NO_CONTEXT;
    g_EglSurface = EGL_NO_SURFACE;

    if (g_javaEnv && g_App && g_App->activity)
    {
        if (g_nativeActivityClazz)
            g_javaEnv->DeleteGlobalRef(g_nativeActivityClazz);
        g_App->activity->vm->DetachCurrentThread();
    }
    g_nativeActivityClazz = nullptr;
    g_javaEnv = nullptr;

    if (g_App && g_App->window)
        ANativeWindow_release(g_App->window);

    g_Initialized = false;
}

static void MainLoopStep()
{
    if (g_EglDisplay == EGL_NO_DISPLAY || g_EglSurface == EGL_NO_SURFACE)
        return;

    ImGuiIO& io = ImGui::GetIO();

    // Drain any character or key events sent from the Java UI thread.
    {
        std::vector<unsigned int> chars;
        std::vector<ImGuiKey> keys;
        {
            std::lock_guard<std::mutex> lk(g_JniInputMutex);
            chars.swap(g_PendingChars);
            keys.swap(g_PendingKeys);
        }
        for (unsigned int ch : chars)
            io.AddInputCharacter(ch);
        for (ImGuiKey key : keys)
        {
            io.AddKeyEvent(key, true);
            io.AddKeyEvent(key, false);
        }
    }

    // Long-press right-click detection (~0.45s stationary single finger).
    if (g_Touch.fingerDown && !g_Touch.twoFingerActive &&
        !g_Touch.movedTooFar && !g_Touch.longPressFired)
    {
        double elapsed = ImGui::GetTime() - g_Touch.downTime;
        if (elapsed >= 0.45)
        {
            g_Touch.longPressFired = true;
            PerformHapticFeedback(0);
            // Release left click and synthesize right click at finger location
            io.AddMouseButtonEvent(0, false);
            io.AddMousePosEvent(g_Touch.lastPos.x, g_Touch.lastPos.y);
            io.AddMouseButtonEvent(1, true);
            io.AddMouseButtonEvent(1, false);
        }
    }

    // Clear stuck touch hover position a few frames after touch release so
    // widgets don't stay highlighted forever, without breaking trickle-queued click/release handling.
    if (!g_Touch.fingerDown && g_Touch.clearHoverFrames > 0)
    {
        if (!io.MouseDown[0] && !io.MouseReleased[0] && !ImGui::GetCurrentContext()->InputEventsQueue.Size)
        {
            --g_Touch.clearHoverFrames;
            if (g_Touch.clearHoverFrames == 0)
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
    }

    // Handle the back button: close open popups / cancel modes / return to Canvas first, then quit.
    if (g_backPressed)
    {
        g_backPressed = false;
        if (!EditorHandleBack())
            EditorRequestShutdown();
    }

    EditorBeginFrame();
    if (EditorWantsShutdown())
    {
        ANativeActivity_finish(g_App->activity);
        return;
    }

    // Soft keyboard and haptics are driven by the editor's ImRad user data.
    if (ImRad::GetUserData().imeType != g_ImeType) {
        g_ImeType = ImRad::GetUserData().imeType;
        ShowSoftKeyboardInput(g_ImeType);
    }
    if (ImRad::GetUserData().longPressID != g_longPressID) {
        g_longPressID = ImRad::GetUserData().longPressID;
        if (g_longPressID)
            PerformHapticFeedback(0);
    }

    // Font loading happens between frames: it rebuilds the ImGui font atlas,
    // which is illegal while a frame is active (that used to crash in the
    // first frame; the desktop loop has always done it this way).
    EditorLoadStyle();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplAndroid_NewFrame();

    // Feed Android status bar, navigation bar, and soft keyboard insets into ImGui's
    // main viewport before NewFrame() so WorkPos / WorkSize keep all windows, menus,
    // and modal popups inside the visible safe area above the keyboard.
    {
        ImGuiViewportP* vp = (ImGuiViewportP*)ImGui::GetMainViewport();
        const auto& ud = ImRad::GetUserData();
        vp->BuildWorkInsetMin = ud.displayOffsetMin;
        vp->BuildWorkInsetMax = {
            ud.displayOffsetMax.x,
            ud.displayOffsetMax.y + (float)ud.kbdHeight
        };
    }

    ImGui::NewFrame();

    EditorFrame(true);

    const ImVec4 clear_color(0.19f, 0.23f, 0.26f, 1.00f);
    ImGui::Render();
    glViewport(0, 0, (int)ImGui::GetIO().DisplaySize.x, (int)ImGui::GetIO().DisplaySize.y);
    glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w,
                 clear_color.z * clear_color.w, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    eglSwapBuffers(g_EglDisplay, g_EglSurface);
}

// ---------------------------------------------------------------------------
// Native activity glue
// ---------------------------------------------------------------------------

static void handleAppCmd(struct android_app* app, int32_t appCmd)
{
    switch (appCmd)
    {
    case APP_CMD_INIT_WINDOW:
        PlatformInit(app);
        break;
    case APP_CMD_TERM_WINDOW:
        if (g_Initialized && ImGui::GetIO().IniFilename)
            ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
        FreeMem();
        break;
    case APP_CMD_PAUSE:
    case APP_CMD_STOP:
    case APP_CMD_SAVE_STATE:
        if (g_Initialized && ImGui::GetIO().IniFilename)
            ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONFIG_CHANGED:
        // Rotation and window size changes are reported by the activity; the
        // ImGui backend picks up the new surface size on the next frame.
        break;
    case APP_CMD_GAINED_FOCUS:
        // The editor reloads files changed on disk when it regains focus; this
        // is handled inside EditorFrame(). Nothing to do here.
        break;
    default:
        break;
    }
}

static int32_t handleInputEvent(struct android_app* app, AInputEvent* inputEvent)
{
    if (!g_Initialized)
        return 0;

    int32_t event_type = AInputEvent_getType(inputEvent);
    if (event_type == AINPUT_EVENT_TYPE_MOTION)
    {
        int32_t source = AInputEvent_getSource(inputEvent);
        if ((source & AINPUT_SOURCE_TOUCHSCREEN) == AINPUT_SOURCE_TOUCHSCREEN)
        {
            ImGuiIO& io = ImGui::GetIO();
            int32_t action = AMotionEvent_getAction(inputEvent);
            int32_t actionMasked = action & AMOTION_EVENT_ACTION_MASK;
            size_t pointerCount = AMotionEvent_getPointerCount(inputEvent);

            // Multi-touch (2+ fingers): pinch-to-zoom & two-finger pan on design canvas
            if (pointerCount >= 2)
            {
                ImVec2 p0(AMotionEvent_getX(inputEvent, 0), AMotionEvent_getY(inputEvent, 0));
                ImVec2 p1(AMotionEvent_getX(inputEvent, 1), AMotionEvent_getY(inputEvent, 1));
                ImVec2 mid((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                float dx = p1.x - p0.x;
                float dy = p1.y - p0.y;
                float span = std::sqrt(dx * dx + dy * dy);

                if (!g_Touch.twoFingerActive || actionMasked == AMOTION_EVENT_ACTION_POINTER_DOWN)
                {
                    g_Touch.twoFingerActive = true;
                    g_Touch.movedTooFar = true;
                    g_Touch.longPressFired = true;
                    g_Touch.prevMid = mid;
                    g_Touch.prevSpan = span;
                    g_Touch.twoFingerCanvasGesture =
                        EditorIsPointInDesignCanvas(mid.x, mid.y) ||
                        EditorIsPointInDesignCanvas(p0.x, p0.y) ||
                        EditorIsPointInDesignCanvas(p1.x, p1.y);

                    // Release any in-flight single-finger left click so widgets don't get dragged
                    io.AddMouseButtonEvent(0, false);
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
                }
                else if (actionMasked == AMOTION_EVENT_ACTION_MOVE)
                {
                    if (g_Touch.twoFingerCanvasGesture)
                    {
                        float panDx = mid.x - g_Touch.prevMid.x;
                        float panDy = mid.y - g_Touch.prevMid.y;
                        float zoomMult = (g_Touch.prevSpan > 12.f && span > 12.f)
                            ? (span / g_Touch.prevSpan)
                            : 1.f;
                        EditorApplyCanvasGesture(panDx, panDy, zoomMult, mid.x, mid.y);
                    }
                    g_Touch.prevMid = mid;
                    g_Touch.prevSpan = span;
                }
                else if (actionMasked == AMOTION_EVENT_ACTION_POINTER_UP ||
                         actionMasked == AMOTION_EVENT_ACTION_UP ||
                         actionMasked == AMOTION_EVENT_ACTION_CANCEL)
                {
                    if (pointerCount <= 2)
                    {
                        // Keep twoFingerActive true until the remaining finger also lifts
                        // so lifting from 2->1 finger doesn't trigger an accidental click!
                        g_Touch.prevSpan = 0.f;
                    }
                }
                return 1;
            }

            // Single pointer events
            float x = AMotionEvent_getX(inputEvent, 0);
            float y = AMotionEvent_getY(inputEvent, 0);

            if (actionMasked == AMOTION_EVENT_ACTION_DOWN)
            {
                g_Touch.fingerDown = true;
                g_Touch.movedTooFar = false;
                g_Touch.longPressFired = false;
                g_Touch.twoFingerActive = false;
                g_Touch.twoFingerCanvasGesture = false;
                g_Touch.clearHoverFrames = 0;
                g_Touch.downTime = ImGui::GetTime();
                g_Touch.downPos = { x, y };
                g_Touch.lastPos = { x, y };
            }
            else if (actionMasked == AMOTION_EVENT_ACTION_MOVE)
            {
                if (g_Touch.twoFingerActive)
                    return 1; // swallow leftover single finger after a 2-finger gesture

                g_Touch.lastPos = { x, y };
                float slop = 10.f * (ImRad::GetUserData().dpiScale > 0.f ? ImRad::GetUserData().dpiScale : 1.f);
                float dx = x - g_Touch.downPos.x;
                float dy = y - g_Touch.downPos.y;
                if (dx * dx + dy * dy > slop * slop)
                    g_Touch.movedTooFar = true;

                if (g_Touch.longPressFired)
                {
                    // Context menu already opened by long press; let finger move highlight menu items
                    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                    io.AddMousePosEvent(x, y);
                    return 1;
                }
            }
            else if (actionMasked == AMOTION_EVENT_ACTION_UP ||
                     actionMasked == AMOTION_EVENT_ACTION_CANCEL)
            {
                bool wasTwoFinger = g_Touch.twoFingerActive;
                bool wasLongPress = g_Touch.longPressFired;

                g_Touch.fingerDown = false;
                g_Touch.twoFingerActive = false;
                g_Touch.twoFingerCanvasGesture = false;
                g_Touch.longPressFired = false;
                g_Touch.clearHoverFrames = 2;

                if (wasTwoFinger)
                {
                    io.AddMouseButtonEvent(0, false);
                    return 1;
                }
                if (wasLongPress)
                {
                    // If the user held and dragged onto a popup menu item, tap-select it on release;
                    // if they lifted without moving, keep the context menu open!
                    if (g_Touch.movedTooFar)
                    {
                        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                        io.AddMousePosEvent(x, y);
                        io.AddMouseButtonEvent(0, true);
                        io.AddMouseButtonEvent(0, false);
                    }
                    return 1;
                }
            }
        }
    }

    return ImGui_ImplAndroid_HandleInputEvent(inputEvent);
}

void android_main(struct android_app* app)
{
    g_App = app;
    app->onAppCmd = handleAppCmd;
    app->onInputEvent = handleInputEvent;
    SetAndroidApp(app);

    while (true)
    {
        int out_events;
        struct android_poll_source* out_data;

        // Block while the app is not visible, poll otherwise.
        while (ALooper_pollOnce(g_Initialized ? 0 : -1, nullptr, &out_events,
                                (void**)&out_data) >= 0)
        {
            if (out_data != nullptr)
                out_data->process(app, out_data);

            if (app->destroyRequested != 0)
            {
                if (g_Initialized)
                    PlatformShutdown();
                return;
            }
        }

        MainLoopStep();
    }
}
