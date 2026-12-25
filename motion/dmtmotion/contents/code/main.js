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

function showVeil(dialog) {
    if (!veilShader || !dialog.modal || dialog.dmtVeilParents || effects.hasActiveFullScreenEffect)
        return;

    dialog.dmtVeilParents = dialog.mainWindows().filter((parent) => parent.visible);
    for (const parent of dialog.dmtVeilParents) {
        parent.dmtModalCount = (parent.dmtModalCount || 0) + 1;
        if (parent.dmtModalCount > 1 || (parent.dmtVeil && redirect(parent.dmtVeil, Effect.Forward, 0)))
            continue;
        parent.dmtVeil = set({
            window: parent,
            type: Effect.Shader,
            fragmentShader: veilShader,
            from: 0,
            to: 1,
            duration: animationTime(160),
            curve: QEasingCurve.InOutSine,
            keepAlive: false
        });
    }
}

function hideVeil(dialog) {
    for (const parent of dialog.dmtVeilParents || []) {
        if (!parent)
            continue;
        parent.dmtModalCount -= 1;
        if (parent.dmtModalCount === 0 && parent.dmtVeil)
            redirect(parent.dmtVeil, Effect.Backward);
    }
    delete dialog.dmtVeilParents;
}

function track(window) {
    manage(window);
    window.windowModalityChanged.connect(() => {
        if (window.modal)
            showVeil(window);
        else
            hideVeil(window);
    });
    showVeil(window);
}

for (const window of effects.stackingOrder)
    track(window);
effects.windowAdded.connect((window) => {
    track(window);
    added(window);
});
effects.windowClosed.connect((window) => {
    hideVeil(window);
    closed(window);
});
