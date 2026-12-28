// The back button of Android: from a field to the menu. False means: leave the app.
window.androidBack = () => {
    const now = casibari.state();
    if (!now || now.view === 0) return false;
    dispatchEvent(new KeyboardEvent("keydown", {code: "Escape"}));
    return true;
};
