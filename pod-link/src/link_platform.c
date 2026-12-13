/* link_platform.c - the link cable: what joins this unit's link port to its
 * partner's, in the browser. Taken from the SDK's platform.c on branch 8k100
 * (commit 41f7bab), where it sat between save storage and the lifecycle. Like
 * platform.c, it builds only with emcc.
 *
 * link.c calls it through the rc__PlatformLink* functions in link_internal.h. */

#ifndef __EMSCRIPTEN__
#error "The Roswell Color SDK targets WebAssembly. Build it with emcc."
#endif

#include <emscripten/emscripten.h>

#include "link_internal.h"

/* The cable is plugged in the first time the game opens its port, and stays
 * plugged until the page closes. It runs over one of two transports, which the
 * page picks by setting Module.rcLinkTransport before the program starts:
 *
 *   "local"   (the default) a BroadcastChannel, between pages of the same site
 *             in the same browser. The first two units to plug in are paired;
 *             a third waits until one of them leaves.
 *   "webrtc"  between browsers. Not built yet: the cable stays unplugged.
 *
 * Units send each other messages of five kinds. "hello" asks for a partner,
 * "offer" and "accept" pair two units, "bye" unpairs them, "port" says whether
 * the sender's port is open, and "data" carries bytes. Arrived bytes wait in
 * a queue of at most 1,024 (1.25 seconds of the line) for the port to take
 * them; beyond that they are dropped, and Lost reports it. */
EM_JS(void, rc_JsLinkPlug, (void), {
    if (Module.rcLink) return;

    var link = {
        id: Math.random().toString(36).slice(2) + Date.now().toString(36),
        partner: null,
        partnerOpen: false,
        open: false,
        waiting: [],
        lost: false,
        post: function(type, fields) { }
    };
    Module.rcLink = link;

    var arrive = function(m) {
        var i;
        if (m.type === "port") {
            link.partnerOpen = !!m.open;
        } else if (m.type === "data" && link.open) {
            for (i = 0; i < m.bytes.length; i++) {
                if (link.waiting.length < 1024) link.waiting.push(m.bytes[i]);
                else link.lost = true;
            }
        }
    };

    var local = function() {
        var channel = new BroadcastChannel("rc.link");
        var post = function(type, to, fields) {
            var m = fields || {};
            m.type = type;
            m.from = link.id;
            m.to = to;
            channel.postMessage(m);
        };
        var pair = function(id) {
            link.partner = id;
            link.partnerOpen = false;
            post("port", id, { open: link.open });
        };
        var unpair = function() {
            link.partner = null;
            link.partnerOpen = false;
            link.waiting = [];
            post("hello", null);
        };

        link.post = function(type, fields) {
            if (link.partner) post(type, link.partner, fields);
        };
        channel.onmessage = function(e) {
            var m = e.data;
            if (!m || m.from === link.id || (m.to && m.to !== link.id)) return;
            if (m.type === "hello") {
                if (!link.partner) post("offer", m.from);
            } else if (m.type === "offer") {
                if (link.partner) return;
                post("accept", m.from);
                pair(m.from);
            } else if (m.type === "accept") {
                if (link.partner === m.from) return;
                if (link.partner) post("bye", m.from);
                else pair(m.from);
            } else if (m.type === "bye") {
                if (m.from === link.partner) unpair();
            } else if (m.from === link.partner) {
                arrive(m);
            }
        };
        window.addEventListener("pagehide", function() {
            if (link.partner) post("bye", link.partner);
        });
        post("hello", null);
    };

    var webrtc = function() {
        console.warn("[rc] the WebRTC link is not built yet; the link cable stays unplugged");
    };

    if (Module.rcLinkTransport === "webrtc") webrtc();
    else if (window.BroadcastChannel) local();
    else console.warn("[rc] this browser has no BroadcastChannel; the link cable stays unplugged");
})

EM_JS(void, rc_JsLinkPort, (int Open), {
    var link = Module.rcLink;
    if (!link) return;
    link.open = !!Open;
    if (!link.open) {
        link.waiting = [];
        link.lost = false;
    }
    link.post("port", { open: link.open });
})

EM_JS(int, rc_JsLinkPartner, (void), {
    var link = Module.rcLink;
    return link && link.partner && link.partnerOpen ? 1 : 0;
})

EM_JS(void, rc_JsLinkSend, (const uint8_t *Bytes, int Count), {
    var link = Module.rcLink;
    if (link) link.post("data", { bytes: HEAPU8.slice(Bytes, Bytes + Count) });
})

EM_JS(int, rc_JsLinkReceive, (uint8_t *Out, int Max), {
    var link = Module.rcLink, n, i;
    if (!link) return 0;
    n = Math.min(Max, link.waiting.length);
    for (i = 0; i < n; i++) HEAPU8[Out + i] = link.waiting[i];
    link.waiting.splice(0, n);
    return n;
})

EM_JS(int, rc_JsLinkLost, (void), {
    var link = Module.rcLink, lost;
    if (!link) return 0;
    lost = link.lost;
    link.lost = false;
    return lost ? 1 : 0;
})

void rc__PlatformLinkPlug(void)                             { rc_JsLinkPlug(); }
void rc__PlatformLinkPort(bool Open)                        { rc_JsLinkPort(Open ? 1 : 0); }
bool rc__PlatformLinkPartner(void)                          { return rc_JsLinkPartner() != 0; }
void rc__PlatformLinkSend(const uint8_t *Bytes, int Count)  { rc_JsLinkSend(Bytes, Count); }
int  rc__PlatformLinkReceive(uint8_t *Out, int Max)         { return rc_JsLinkReceive(Out, Max); }
bool rc__PlatformLinkLost(void)                             { return rc_JsLinkLost() != 0; }
