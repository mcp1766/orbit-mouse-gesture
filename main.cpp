#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/input/Keys.hpp>
#include <hyprland/src/devices/IPointer.hpp>
#include <hyprland/src/desktop/state/ViewState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/layout/target/Target.hpp>

#include <linux/input-event-codes.h>
#include <wayland-server-protocol.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>

using MouseButtonListener = decltype(
    Event::bus()->m_events.input.mouse.button.listen(
        std::function<void(IPointer::SButtonEvent, Event::SCallbackInfo&)>{}
    )
);

using MouseMoveListener = decltype(
    Event::bus()->m_events.input.mouse.move.listen(
        std::function<void(Vector2D, Event::SCallbackInfo&)>{}
    )
);

static std::optional<MouseButtonListener> g_mouseButtonListener;
static std::optional<MouseMoveListener> g_mouseMoveListener;

struct SGestureState {
    WP<Desktop::View::CWindow> window;
    Vector2D startCursor;
    CBox startBox;
    bool active = false;
};

static SGestureState g_drag;
static SGestureState g_resize;

static void resetGesture(SGestureState& gesture) {
    gesture.window.reset();
    gesture.active = false;
}

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    if (std::string(__hyprland_api_get_hash()) !=
        std::string(__hyprland_api_get_client_hash())) {
        throw std::runtime_error("Orbit Mouse Gesture: incompatible Hyprland headers");
        }

        g_mouseButtonListener.emplace(
            Event::bus()->m_events.input.mouse.button.listen(
                [](IPointer::SButtonEvent event, Event::SCallbackInfo& info) {
                    if (!event.mouse || !g_pInputManager)
                        return;

                    // Terminer un déplacement ou un redimensionnement.
                    if (event.state == WL_POINTER_BUTTON_STATE_RELEASED) {
                        if (event.button == BTN_LEFT && g_drag.active) {
                            info.cancelled = true;
                            resetGesture(g_drag);
                            return;
                        }

                        if (event.button == BTN_RIGHT && g_resize.active) {
                            info.cancelled = true;
                            resetGesture(g_resize);
                            return;
                        }

                        return;
                    }

                    if (event.state != WL_POINTER_BUTTON_STATE_PRESSED ||
                        g_drag.active || g_resize.active)
                        return;

                    const auto mods = g_pInputManager->getModsFromAllKBs();
                    if (!(mods & Input::HL_MODIFIER_META))
                        return;

                    const auto pos = g_pInputManager->getMouseCoordsInternal();
                    auto window = Desktop::viewState()->hitTest().windowAt(
                        pos,
                        Desktop::View::WINDOW_ONLY
                    );

                    if (!window || window->isFloating())
                        return;

                    auto target = window->layoutTarget();
                    if (!target || target->floating())
                        return;

                    if (event.button == BTN_LEFT) {
                        // SUPER + clic gauche : déplacement libre.
                        g_drag.window = window->m_self;
                        g_drag.startCursor = pos;
                        g_drag.startBox = target->position();
                        g_drag.active = true;
                        info.cancelled = true;
                    } else if (event.button == BTN_RIGHT) {
                        // SUPER + clic droit : redimensionnement depuis le centre.
                        g_resize.window = window->m_self;
                        g_resize.startCursor = pos;
                        g_resize.startBox = target->position();
                        g_resize.active = true;
                        info.cancelled = true;
                    }
                }
            )
        );

        g_mouseMoveListener.emplace(
            Event::bus()->m_events.input.mouse.move.listen(
                [](Vector2D pos, Event::SCallbackInfo& info) {
                    if (g_resize.active) {
                        auto window = g_resize.window.lock();
                        if (!window) {
                            resetGesture(g_resize);
                            return;
                        }

                        auto target = window->layoutTarget();
                        if (!target || target->floating()) {
                            resetGesture(g_resize);
                            return;
                        }

                        const double dw = pos.x - g_resize.startCursor.x;
                        const double dh = pos.y - g_resize.startCursor.y;

                        CBox box = g_resize.startBox;
                        const double centerX = box.x + box.w / 2.0;
                        const double centerY = box.y + box.h / 2.0;

                        box.w = std::max(160.0, box.w + dw);
                        box.h = std::max(120.0, box.h + dh);
                        box.x = centerX - box.w / 2.0;
                        box.y = centerY - box.h / 2.0;

                        target->setPositionGlobal(box);
                        info.cancelled = true;
                        return;
                    }

                    if (!g_drag.active)
                        return;

                    auto window = g_drag.window.lock();
                    if (!window) {
                        resetGesture(g_drag);
                        return;
                    }

                    auto target = window->layoutTarget();
                    if (!target || target->floating()) {
                        resetGesture(g_drag);
                        return;
                    }

                    const double dx = pos.x - g_drag.startCursor.x;
                    const double dy = pos.y - g_drag.startCursor.y;

                    CBox box = g_drag.startBox;
                    box.x += dx;
                    box.y += dy;

                    target->setPositionGlobal(box);
                    info.cancelled = true;
                }
            )
        );

        return {
            "Orbit Mouse Gesture",
            "Free tiled window dragging and resizing for Orbit",
            "Custom",
            "0.2"
        };
}

APICALL EXPORT void PLUGIN_EXIT() {
    resetGesture(g_drag);
    resetGesture(g_resize);

    g_mouseMoveListener.reset();
    g_mouseButtonListener.reset();
}
