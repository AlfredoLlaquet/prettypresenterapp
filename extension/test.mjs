// Run with Node.js. The fixtures have no network access or browser profile.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

function read(name) {
    return readFileSync(new URL(name, import.meta.url), "utf8");
}

const manifest = JSON.parse(read("./addon/manifest.json"));
assert.deepEqual(manifest.permissions, ["nativeMessaging"]);
assert.deepEqual(manifest.content_scripts[0].matches, ["https://music.youtube.com/*"]);
assert(read("./host.cpp").includes(manifest.browser_specific_settings.gecko.id));

function listener() {
    return {addListener(callback) { this.call = callback; }};
}

function port() {
    return {
        name: "song", onMessage: listener(), onDisconnect: listener(),
        sent: [], postMessage(packet) { this.sent.push(packet); },
        disconnect() { this.closed = true; }
    };
}

const tab = port();
const media = {readyState: 4, paused: false, duration: 179.1, currentTime: 32.5};
const events = {};
let tick, ad = false, clicks = 0;
const bar = {
    querySelector(selector) {
        if (selector === ".title") return {textContent: "Singing in June"};
        if (selector.startsWith(".byline")) return {textContent: "The Trio • An Album • 1988"};
        if (selector.startsWith("#thumbnail")) return {src: "https://example.test/a.jpg"};
        if (selector === ".next-button") return {click() { ++clicks; }};
    }
};

const context = {
    document: {
        querySelector(selector) {
            if (selector === "ytmusic-player-bar") return bar;
            if (selector === "#movie_player.ad-showing") return ad;
            if (selector.includes("video")) return media;
        },
        addEventListener(event, callback) { events[event] = callback; }
    },
    URL,
    location: {href: "https://music.youtube.com/watch?v=example&list=private"},
    setInterval(callback) { tick = callback; },
    chrome: {runtime: {connect() { return tab; }}}
};
runInNewContext(read("./addon/song.js"), context);
assert.deepEqual(JSON.parse(JSON.stringify(tab.sent[0])), {
    title: "Singing in June", artist: "The Trio", album: "An Album",
    durationMs: 179100, positionMs: 32500, playing: true, id: "example",
    artUrl: "https://example.test/a.jpg"
});
tab.onMessage.call("Next");
tab.onMessage.call("NotACommand");
assert.equal(clicks, 1);
media.paused = true;
events.pause();
assert.equal(tab.sent.at(-1).playing, false);
ad = true;
tick();
assert.equal(Object.keys(tab.sent.at(-1)).length, 0);

const host = port();
const runtime = {
    onConnect: listener(),
    connectNative(name) {
        assert.equal(name, "org.prettyapps.presenter");
        return host;
    }
};
runInNewContext(read("./addon/connection.js"), {browser: {runtime}});
const privateTab = port();
privateTab.sender = {tab: {incognito: true}, url: context.location.href};
runtime.onConnect.call(privateTab);
assert(privateTab.closed);
const normalTab = port();
normalTab.sender = {tab: {incognito: false}, url: context.location.href};
runtime.onConnect.call(normalTab);
normalTab.onMessage.call(tab.sent[0]);
assert.equal(host.sent[0].title, "Singing in June");
host.onMessage.call({action: "PlayPause"});
host.onMessage.call({action: "NotACommand"});
assert.deepEqual(normalTab.sent, ["PlayPause"]);
normalTab.onDisconnect.call();
assert(host.closed);
console.log("Song details, pause, advertising, private tabs and playback controls passed.");
