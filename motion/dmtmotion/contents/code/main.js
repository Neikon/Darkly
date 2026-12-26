// SPDX-License-Identifier: GPL-2.0-or-later
"use strict";

const neutral = { value1: 0, value2: 0 };
const normalSize = { value1: 1, value2: 1 };

function center(rect) {
    return { x: rect.x + rect.width / 2, y: rect.y + rect.height / 2 };
}

function motionTime(distance) {
    return animationTime(Math.round(Math.min(340, 140 + Math.sqrt(distance) * 6)));
}

function axisTrack(type, from, to, duration, fastAxis, returning, identity) {
    const curve = returning ? QEasingCurve.InExpo : QEasingCurve.OutExpo;
    const fast = Math.max(1, Math.round(duration * 0.6));
    return ["value1", "value2"].map((axis) => {
        const start = Object.assign({}, identity);
        const end = Object.assign({}, identity);
        start[axis] = from[axis];
        end[axis] = to[axis];
        return {
            type, from: start, to: end,
            duration: axis === fastAxis ? fast : duration,
            delay: axis === fastAxis && returning ? duration - fast : 0,
            curve
        };
    });
}

function followOrigin(window, target, closing, horizontalFirst, fade) {
    const bounds = window.geometry;
    if (bounds.width <= 0 || bounds.height <= 0)
        return null;

    const start = center(bounds);
    const origin = center(target);
    const offset = { value1: origin.x - start.x, value2: origin.y - start.y };
    const size = { value1: target.width / bounds.width, value2: target.height / bounds.height };
    const distance = Math.max(Math.hypot(offset.value1, offset.value2),
                              Math.abs(bounds.width - target.width), Math.abs(bounds.height - target.height));
    const duration = motionTime(distance);
    if (duration <= 0)
        return null;

    const fastAxis = horizontalFirst ? "value1" : "value2";
    const translation = axisTrack(Effect.Translation, closing ? neutral : offset, closing ? offset : neutral,
                                  duration, fastAxis, closing, neutral);
    const scale = axisTrack(Effect.Scale, closing ? normalSize : size, closing ? size : normalSize,
                            duration, fastAxis, closing, normalSize);
    const animations = translation.concat(scale);
    if (fade) {
        const half = Math.max(1, Math.round(duration / 2));
        animations.push({
            type: Effect.Opacity, from: closing ? 1 : 0, to: closing ? 0 : 1,
            duration: half, delay: closing ? duration - half : 0, curve: QEasingCurve.InOutSine
        });
    } else {
        animations.push({ type: Effect.CrossFadePrevious, from: 0, to: 1 });
    }
    return animate({ window, duration, animations, keepAlive: fade });
}

function popupOrigin(window) {
    const bounds = window.geometry;
    const cursor = effects.cursorPos;
    if (!cursor || !isFinite(cursor.x) || !isFinite(cursor.y))
        return null;
    const x = Math.max(bounds.x, Math.min(cursor.x, bounds.x + bounds.width));
    const y = Math.max(bounds.y, Math.min(cursor.y, bounds.y + bounds.height));
    if (Math.hypot(x - cursor.x, y - cursor.y) > 48)
        return null;
    return { x: x - 2, y: y - 2, width: 4, height: 4 };
}

function isAppPopup(window) {
    return (window.popupWindow || window.popupMenu || window.dropdownMenu || window.tooltip || window.comboBox)
        && !window.outline && !window.onScreenDisplay && !window.appletPopup
        && !window.desktopWindow && !window.dock && !window.splash && !window.lockScreen
        && !/^(plasmashell|kscreenlocker|ksmserver|ksplash)/i.test(window.windowClass);
}

function added(window) {
    if (effects.hasActiveFullScreenEffect || !window.visible || !isAppPopup(window))
        return;
    const origin = popupOrigin(window);
    if (!origin || !effect.grab(window, Effect.WindowAddedGrabRole, true))
        return;
    window.dmtOrigin = origin;
    window.dmtOpen = followOrigin(window, origin, false, false, true);
}

function closed(window) {
    if (effects.hasActiveFullScreenEffect || !window.visible || window.skipsCloseAnimation || !window.dmtOrigin)
        return;
    if (!effect.grab(window, Effect.WindowClosedGrabRole, true))
        return;
    if (window.dmtOpen && redirect(window.dmtOpen, Effect.Backward))
        return;
    followOrigin(window, window.dmtOrigin, true, false, true);
}

function manage(window) {
    if (!window.normalWindow)
        return;

    window.minimizedChanged.connect(() => {
        if (effects.hasActiveFullScreenEffect)
            return;
        const icon = window.iconGeometry;
        if (!icon || icon.width <= 0 || icon.height <= 0)
            return;
        const sameDirection = window.minimized === window.dmtStartedMinimized;
        if (window.dmtMinimize && redirect(window.dmtMinimize, sameDirection ? Effect.Forward : Effect.Backward))
            return;
        window.dmtStartedMinimized = window.minimized;
        window.dmtMinimize = followOrigin(window, icon, window.minimized, false, true);
    });
    window.windowMaximizedStateAboutToChange.connect(() => {
        if (window.visible)
            window.dmtPreviousGeometry = Object.assign({}, window.geometry);
    });
    window.windowMaximizedStateChanged.connect(() => {
        const old = window.dmtPreviousGeometry;
        delete window.dmtPreviousGeometry;
        if (!old || !window.visible || effects.hasActiveFullScreenEffect)
            return;
        if (window.dmtMaximize)
            cancel(window.dmtMaximize);
        const horizontalFirst = window.geometry.width < old.width || window.geometry.height < old.height;
        window.dmtMaximize = followOrigin(window, old, false, horizontalFirst, false);
    });
}

let veilShader = 0;
try {
    veilShader = effect.addFragmentShader(Effect.MapTexture, "veil.frag");
} catch (error) {
    console.warn("DMT Veil:", error.message);
}

const veilReach = 200;
const veiledWindows = new Map();
const blurRole = Effect.WindowForceBlurRole;
const veilBlurOwner = "DMT Veil";

function releaseVeil(window, animation) {
    veiledWindows.delete(window);
    if (window.data(blurRole) === veilBlurOwner)
        window.setData(blurRole, animation.previousBlur ?? null);
}

function isVeilSurface(window) {
    return !window.lockScreen && !window.outline && !window.onScreenDisplay && !window.splash
        && (window.modal || window.dialog || window.popupWindow || window.popupMenu || window.dropdownMenu
            || window.comboBox || window.tooltip || window.appletPopup
            || /(^|[ .])krunner([ .]|$)/i.test(window.windowClass));
}

function isVisible(window) {
    return window.visible && !window.deleted && !window.minimized;
}

function veilParameters(window, surface) {
    const bounds = window.expandedGeometry;
    const rect = surface.geometry;
    if (bounds.width <= 0 || bounds.height <= 0)
        return null;

    const dx = Math.max(bounds.x - (rect.x + rect.width), rect.x - (bounds.x + bounds.width), 0);
    const dy = Math.max(bounds.y - (rect.y + rect.height), rect.y - (bounds.y + bounds.height), 0);
    if (!surface.modal && Math.hypot(dx, dy) >= veilReach)
        return null;

    return {
        veilLeft: (rect.x - bounds.x) / bounds.width,
        veilTop: (rect.y - bounds.y) / bounds.height,
        veilRight: (rect.x + rect.width - bounds.x) / bounds.width,
        veilBottom: (rect.y + rect.height - bounds.y) / bounds.height,
        veilFloor: surface.modal ? 0.18 : 0
    };
}

function applyVeil(window, parameters) {
    const previous = veiledWindows.get(window);
    const key = JSON.stringify(parameters);
    if (previous && previous.key === key) {
        if (!previous.leaving)
            return;
        if (redirect(previous.ids, Effect.Forward, Effect.TerminateAtSource)) {
            previous.leaving = false;
            return;
        }
    }

    if (previous) {
        cancel(previous.ids);
        releaseVeil(window, previous);
    }

    const tracks = Object.keys(parameters).map((uniform) => ({
        type: Effect.ShaderUniform,
        uniform,
        from: parameters[uniform],
        to: parameters[uniform]
    }));
    tracks.push({ type: Effect.ShaderUniform, uniform: "veilAmount", from: previous && !previous.leaving ? 1 : 0, to: 1 });
    const ids = set({
        window,
        fragmentShader: veilShader,
        duration: animationTime(160),
        curve: QEasingCurve.InOutSine,
        keepAlive: false,
        animations: tracks
    });
    if (ids && ids.length) {
        // KWin marks shader animations as transformed. Keep the existing background blur
        // during Veil, which changes the window texture without moving its geometry.
        const previousBlur = window.data(blurRole);
        if (!previousBlur)
            window.setData(blurRole, veilBlurOwner);
        veiledWindows.set(window, { key, ids, previousBlur, leaving: false });
    }
}

function updateVeil(closing) {
    if (!veilShader)
        return;

    const windows = effects.stackingOrder.filter((window) => window !== closing && isVisible(window));
    const surface = effects.hasActiveFullScreenEffect
        ? null
        : windows.slice().reverse().find((window) => isVeilSurface(window) || window.normalWindow);
    const targets = new Set();

    if (surface && isVeilSurface(surface)) {
        const behind = windows.slice(0, windows.indexOf(surface));
        const owners = surface.modal ? surface.mainWindows() : null;
        for (const window of behind) {
            if (owners ? !owners.includes(window) : isVeilSurface(window) || window.lockScreen || window.splash)
                continue;
            const parameters = veilParameters(window, surface);
            if (parameters) {
                targets.add(window);
                applyVeil(window, parameters);
            }
        }
    }

    for (const [window, animation] of veiledWindows) {
        if (window === closing || !isVisible(window)) {
            cancel(animation.ids);
            releaseVeil(window, animation);
        } else if (!targets.has(window) && !animation.leaving) {
            animation.leaving = true;
            if (!redirect(animation.ids, Effect.Backward, Effect.TerminateAtSource)) {
                cancel(animation.ids);
                releaseVeil(window, animation);
            }
        }
    }
}

effect.animationEnded.connect((window) => {
    const animation = veiledWindows.get(window);
    if (animation && animation.leaving) {
        // KWin reports no usable animation ID. The last track is the Veil fade.
        const fade = animation.ids[animation.ids.length - 1];
        if (!redirect(fade, Effect.Backward, Effect.TerminateAtSource))
            releaseVeil(window, animation);
    }
});

function track(window) {
    // Drop ownership left behind if the effect was reloaded with a menu open.
    if (window.data(blurRole) === veilBlurOwner)
        window.setData(blurRole, null);
    manage(window);
    window.windowModalityChanged.connect(() => updateVeil());
    window.windowFrameGeometryChanged.connect(() => updateVeil());
    window.windowHiddenChanged.connect(() => updateVeil());
}

for (const window of effects.stackingOrder)
    track(window);
effects.stackingOrderChanged.connect(() => updateVeil());
effects.activeFullScreenEffectChanged.connect(() => updateVeil());
effects.windowAdded.connect((window) => {
    track(window);
    added(window);
    updateVeil();
});
effects.windowClosed.connect((window) => {
    closed(window);
    updateVeil(window);
});
effects.windowDeleted.connect((window) => {
    veiledWindows.delete(window);
    updateVeil(window);
});
updateVeil();
