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

let veilEnabled = effect.readConfig("VeilEnabled", true) !== false;
const veilReach = 200;
const veiledWindows = new Map();
const veilAnchors = new WeakMap();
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

function containsPoint(rect, point) {
    return point.x >= rect.x && point.x < rect.x + rect.width
        && point.y >= rect.y && point.y < rect.y + rect.height;
}

function popupTriggerRect(surface, cursor, bounds) {
    const popup = surface.geometry;
    const bottom = popup.y + popup.height;
    const offset = Math.max(popup.y - cursor.y, cursor.y - bottom);
    const inset = surface.comboBox || offset >= 4 ? 0 : Math.min(12, popup.width / 4);

    // shortcut: the scripting API exposes the popup geometry, use the actual control bounds if they become available.
    // An opening aligned with the control spans its width. Context menus usually start at the pointer.
    if (!surface.tooltip && !surface.popupMenu && offset > 0 && offset <= 48
        && cursor.x >= popup.x + inset && cursor.x <= popup.x + popup.width - inset) {
        const height = Math.max(36, offset + 12);
        const above = cursor.y < popup.y;
        const top = Math.max(bounds.y, above ? popup.y - height : bottom);
        const end = Math.min(bounds.y + bounds.height, above ? popup.y : bottom + height);
        const left = Math.max(bounds.x, popup.x);
        const right = Math.min(bounds.x + bounds.width, popup.x + popup.width);
        if (right > left && end > top)
            return { x: left, y: top, width: right - left, height: end - top };
    }
    return { x: cursor.x - 22, y: cursor.y - 22, width: 44, height: 44 };
}

function decorationTooltipAnchor(surface, windows, cursor) {
    // KWin's own tooltips are internal QWindows. The script sees them as popups, without a transient parent.
    const windowTypeMask = 0xff; // Qt::WindowType_Mask
    const toolTipType = 0x0d; // Qt::ToolTip
    if ((surface.internalWindow?.flags & windowTypeMask) !== toolTipType)
        return null;

    const owner = windows.slice().reverse().find((window) => containsPoint(window.geometry, cursor));
    const titlebarHeight = owner?.contentsRect?.y;
    if (!owner?.hasDecoration || !titlebarHeight || cursor.y >= owner.geometry.y + titlebarHeight)
        return null;

    const frame = owner.geometry;
    // shortcut: the scripting API exposes the title bar height, use the button bounds if they become available.
    const width = Math.max(24, Math.min(44, titlebarHeight));
    const left = Math.max(frame.x, cursor.x - width / 2);
    const right = Math.min(frame.x + frame.width, cursor.x + width / 2);
    return { owner, rect: { x: left, y: frame.y, width: right - left, height: titlebarHeight } };
}

function veilAnchor(surface, windows) {
    if (surface.modal || !isVeilSurface(surface))
        return null;

    const popup = surface.geometry;
    const previous = veilAnchors.get(surface);
    if (previous && ["x", "y", "width", "height"].every((key) => previous.popup[key] === popup[key]))
        return previous.anchor;

    const parent = surface.transientFor();
    const inherited = parent && veilAnchors.get(parent);
    const cursor = effects.cursorPos;
    let anchor = inherited ? inherited.anchor : null;
    if (!inherited && cursor && popupOrigin(surface)) {
        anchor = decorationTooltipAnchor(surface, windows, cursor);
        const owner = anchor ? null : windows.slice().reverse().find((window) =>
            (parent ? window === parent : window.windowClass.split(" ", 1)[0] === surface.windowClass.split(" ", 1)[0])
                && containsPoint(window.geometry, cursor));
        if (owner?.dock) {
            // Plasma publishes the task button rectangle on the task's application window.
            const task = windows.find((window) => window.normalWindow && containsPoint(window.iconGeometry, cursor));
            const size = Math.min(owner.geometry.width, owner.geometry.height, 48);
            const rect = task ? task.iconGeometry
                : { x: cursor.x - size / 2, y: cursor.y - size / 2, width: size, height: size };
            anchor = { owner, rect };
        } else if (owner && !isVeilSurface(owner)) {
            anchor = { owner, rect: popupTriggerRect(surface, cursor, owner.geometry) };
        }
    }

    veilAnchors.set(surface, { popup, anchor });
    return anchor;
}

function veilParameters(window, surface, anchor) {
    const bounds = window.expandedGeometry;
    const rect = surface.geometry;
    if (bounds.width <= 0 || bounds.height <= 0)
        return null;

    const dx = Math.max(bounds.x - (rect.x + rect.width), rect.x - (bounds.x + bounds.width), 0);
    const dy = Math.max(bounds.y - (rect.y + rect.height), rect.y - (bounds.y + bounds.height), 0);
    if (!surface.modal && Math.hypot(dx, dy) >= veilReach)
        return null;

    const source = anchor?.owner === window ? anchor.rect : null;
    return {
        veilAnchorLeft: source ? (source.x - bounds.x) / bounds.width : 0,
        veilAnchorTop: source ? (source.y - bounds.y) / bounds.height : 0,
        veilAnchorRight: source ? (source.x + source.width - bounds.x) / bounds.width : 0,
        veilAnchorBottom: source ? (source.y + source.height - bounds.y) / bounds.height : 0,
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
    if (!veilShader || !veilEnabled)
        return;

    const windows = effects.stackingOrder.filter((window) => window !== closing && isVisible(window));
    let surface = effects.hasActiveFullScreenEffect
        ? null
        : windows.slice().reverse().find((window) => isVeilSurface(window) || window.normalWindow);
    // Keep Veil centered on the menu when one of its rows opens a tooltip or submenu.
    while (surface && !surface.modal && isVeilSurface(surface)) {
        const parent = surface.transientFor();
        const parentIndex = windows.indexOf(parent);
        if (parentIndex < 0 || parentIndex >= windows.indexOf(surface) || !isVeilSurface(parent))
            break;
        surface = parent;
    }
    const targets = new Set();

    if (surface && isVeilSurface(surface)) {
        const behind = windows.slice(0, windows.indexOf(surface));
        const owners = surface.modal ? surface.mainWindows() : null;
        const anchor = veilAnchor(surface, behind);
        for (const window of behind) {
            if (owners ? !owners.includes(window) : isVeilSurface(window) || window.lockScreen || window.splash)
                continue;
            const parameters = veilParameters(window, surface, anchor);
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

effect.configChanged.connect(() => {
    veilEnabled = effect.readConfig("VeilEnabled", true) !== false;
    if (veilEnabled) {
        updateVeil();
    } else {
        for (const [window, animation] of Array.from(veiledWindows)) {
            cancel(animation.ids);
            releaseVeil(window, animation);
        }
    }
});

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
    window.windowHiddenChanged.connect(() => {
        if (!isVisible(window))
            veilAnchors.delete(window);
        updateVeil();
    });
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
