// PocketOS Labs: browser shell controls for the real Silk host.
// Fullscreen availability depends on the browser; never fake success.
function arcadeControls(canvas, homeState, toggleHome) {
    "use strict";
    const home = document.getElementById("arcade-home");
    const full = document.getElementById("arcade-fullscreen");
    const hint = document.getElementById("arcade-hint");
    const root = document.documentElement;
    const fullscreen = () => document.fullscreenElement || document.webkitFullscreenElement;
    let previous = -2;
    const update = () => {
        const state = homeState();
        if (state === previous) return;
        previous = state;
        home.disabled = state < 0;
        home.textContent = state === 1 ? "Resume" : "HOME";
    };
    home.addEventListener("click", () => {
        if (homeState() < 0) return;
        toggleHome();
        update();
        canvas.focus({preventScroll:true});
    });
    const fullState = () => {
        full.textContent = fullscreen() ? "Exit fullscreen" : "Fullscreen";
        full.setAttribute("aria-pressed", String(!!fullscreen()));
    };
    const suggest = () => {
        hint.textContent = "Safari: Share → Add to Home Screen voor schermvullend spelen.";
        hint.hidden = false;
        setTimeout(() => { hint.hidden = true; }, 8000);
    };
    full.addEventListener("click", async () => {
        try {
            if (fullscreen()) {
                const exit = document.exitFullscreen || document.webkitExitFullscreen;
                if (exit) await exit.call(document);
            } else {
                const enter = root.requestFullscreen || root.webkitRequestFullscreen;
                if (!enter) { suggest(); return; }
                await enter.call(root);
            }
            fullState();
        } catch (_) { suggest(); }
        canvas.focus({preventScroll:true});
    });
    document.addEventListener("fullscreenchange", fullState);
    document.addEventListener("webkitfullscreenchange", fullState);
    return { update };
}
