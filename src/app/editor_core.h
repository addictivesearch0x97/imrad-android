#pragma once

#include <string>

// Interface between the portable editor core (src/imrad.cpp) and the front
// ends that own the window, the GL context and the input pumping:
//
//   desktop -> src/imrad.cpp (main + GLFW)
//   android -> src/app/main_android.cpp (android_native_app_glue + EGL)
//
// Declaring the core here keeps the Android entry point free of the editor's
// internal types.

void InitEditorCore();

/// Loads/reloads the editor style, fonts included.
///
/// MUST be called between frames (after ImGui::EndFrame()/Render() and before
/// the next ImGui::NewFrame()). It clears and rebuilds the font atlas, which is
/// only legal while no frame is active.
void EditorLoadStyle();

/// Draws one editor frame. Call between ImGui::NewFrame() and ImGui::Render().
void EditorFrame(bool focused);

/// Advances the Init/Run state machine; call once per iteration.
void EditorBeginFrame();

/// True when all tabs are closed and shutdown can proceed.
bool EditorWantsShutdown();

/// Asks the editor to close (back button / window close).
void EditorRequestShutdown();

/// Handles Android back navigation inside the editor (closes active drawers,
/// cancels pending widget placement, etc.). Returns true if consumed.
bool EditorHandleBack();

/// Applies a two-finger pan/zoom gesture to the design canvas.
/// `pinchCenter` is in screen coordinates, `scaleFactor` is multiplicative
/// (1.0 = no zoom change), and `panDelta` is screen-space translation.
void EditorApplyCanvasGesture(float pinchCenterX, float pinchCenterY,
                              float scaleFactor, float panDeltaX, float panDeltaY);

/// Returns true if screen point (x, y) lies inside the central design canvas
/// and no modal/popup window is covering it.
bool EditorIsPointInDesignCanvas(float x, float y);

/// Releases per-platform resources owned by the core. Call before destroying
/// the ImGui context.
void EditorShutdown();

// Shared editor state that the front ends need.
extern std::string rootPath;
extern bool reloadStyle;

