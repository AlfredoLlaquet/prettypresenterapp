"use strict";

const runtime = (globalThis.browser ?? globalThis.chrome).runtime;

runtime.onConnect.addListener(tab => {
    if (tab.name !== "song" || !tab.sender?.tab ||
        !tab.sender.url?.startsWith("https://music.youtube.com/") ||
        tab.sender.tab.incognito) {
        tab.disconnect();
        return;
    }
    let host;
    try {
        host = runtime.connectNative("org.prettyapps.presenter");
    } catch {
        tab.disconnect();
        return;
    }

    tab.onDisconnect.addListener(() => host.disconnect());
    host.onDisconnect.addListener(() => {
        const error = host.error ?? runtime.lastError;
        if (error) console.warn("The desktop connection is unavailable.", error.message);
        tab.disconnect();
    });
    tab.onMessage.addListener(song => host.postMessage(song));
    host.onMessage.addListener(command => {
        if (["PlayPause", "Previous", "Next"].includes(command.action))
            tab.postMessage(command.action);
    });
});
