// The back button of Android does what Escape does. False means: leave the app.
window.androidBack = () => {
    const TITLE = 1;
    if (!window.yuana || yuana.engine._yuana_screen() <= TITLE) return false;
    const press = type => dispatchEvent(new KeyboardEvent(type, {code: "Escape"}));
    press("keydown");
    setTimeout(press, 80, "keyup");
    return true;
};
