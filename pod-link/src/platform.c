/* platform.c - the link cable: what joins this unit's link port to its
 * partner's, in the browser. Taken from the SDK's platform.c on branch 8k100
 * (commit 41f7bab), where it sat between save storage and the lifecycle. Like
 * the SDK's platform.c, it builds only with emcc.
 *
 * link.c calls it through the plc__PlatformLink* functions in internal.h. */

#ifndef __EMSCRIPTEN__
#error "The Roswell Color SDK targets WebAssembly. Build it with emcc."
#endif

#include <emscripten/emscripten.h>

#include "internal.h"

/* The cable is plugged in the first time the game opens its port, and stays
 * plugged until the page closes. It runs over one of two transports, which the
 * page picks by setting Module.plcLinkTransport before the program starts:
 *
 *   "local"   (the default) a BroadcastChannel, between pages of the same site
 *             in the same browser. The first four units take seats; a fifth
 *             waits until one of them leaves.
 *   "relay"   between browsers, through a room-code WebSocket server. A stub:
 *             the cable stays unplugged.
 *
 * PLC_BIOS_LOOPBACK, in a debug build, plugs a loopback plug instead.
 *
 * Units send each other messages of five kinds. "hello" asks who is seated,
 * "seat" claims a seat, "bye" leaves it, "port" says whether the sender's port
 * is open, and "data" carries bytes. Arrived bytes wait in a queue of at most
 * 1,024 (1.25 seconds of the line) for the port to take them; beyond that they
 * are dropped, and Lost reports it. */
EM_JS(void, plc_JsLinkPlug, (int Loopback), {
    if (Module.plcLink) return;

    var link = {
        id: Math.random().toString(36).slice(2) + Date.now().toString(36),
        seat: -1,                                   /* PLC_LINK_NO_SEAT */
        partnerOpen: [false, false, false, false],  /* per seat: PLC_LINK_SEATS */
        open: false,
        waiting: [],                                /* { value, seat } */
        lost: false,
        post: function(type, fields) { }
    };
    Module.plcLink = link;

    /* A message from the unit in Seat. */
    var arrive = function(m, seat) {
        var i;
        if (m.type === "port") {
            link.partnerOpen[seat] = !!m.open;
        } else if (m.type === "data" && link.open) {
            for (i = 0; i < m.bytes.length; i++) {
                if (link.waiting.length < 1024) link.waiting.push({ value: m.bytes[i], seat: seat });
                else link.lost = true;
            }
        }
    };

    /* Local: a new unit says "hello", the seated answer with "seat", and after a
     * moment it takes the lowest free seat. Two claiming one: the lower id keeps it. */
    var local = function() {
        var channel = new BroadcastChannel("plc.link");
        var ids = [null, null, null, null];     /* who holds each seat */
        var waited = false;                     /* past the first moment */
        var post = function(type, fields) {
            var m = fields || {};
            m.type = type;
            m.from = link.id;
            channel.postMessage(m);
        };
        var announce = function() {
            post("seat", { seat: link.seat, open: link.open });
        };
        var vacate = function(id) {
            var s = ids.indexOf(id);
            if (s < 0) return;
            ids[s] = null;
            link.partnerOpen[s] = false;
        };
        var take = function() {
            var s = ids.indexOf(null);
            if (!waited || link.seat >= 0 || s < 0) return;
            ids[s] = link.id;
            link.seat = s;
            announce();
        };

        link.post = function(type, fields) {
            if (link.seat >= 0) post(type, fields);
        };
        channel.onmessage = function(e) {
            var m = e.data, s, moved = false;
            if (!m || m.from === link.id) return;
            if (m.type === "hello") {
                if (link.seat >= 0) announce();
            } else if (m.type === "seat") {
                if (m.seat === link.seat) {
                    if (link.id < m.from) { announce(); return; }
                    link.seat = -1;
                    moved = true;
                }
                vacate(m.from);
                ids[m.seat] = m.from;
                link.partnerOpen[m.seat] = !!m.open;
                if (moved) take();
            } else if (m.type === "bye") {
                vacate(m.from);
                take();
            } else if ((s = ids.indexOf(m.from)) >= 0 && link.seat >= 0) {
                arrive(m, s);
            }
        };
        window.addEventListener("pagehide", function() {
            if (link.seat >= 0) post("bye");
        });
        post("hello");
        setTimeout(function() { waited = true; take(); }, 250);
    };

    /* Loopback: seat 0, its own partner; what it posts arrives back. */
    var loopback = function() {
        link.seat = 0;
        link.post = function(type, fields) {
            var m = fields || {};
            m.type = type;
            arrive(m, 0);
        };
    };

    /* Relay, a stub. The page joins a room of up to four seats by code; the
     * server forwards "port", "data", and "bye" between seats. Set link.post
     * and call arrive() as local() does. */
    var relay = function() {
        console.warn("[plc] the relay link is not built yet; the link cable stays unplugged");
    };

    if (Loopback) loopback();
    else if (Module.plcLinkTransport === "relay") relay();
    else if (window.BroadcastChannel) local();
    else console.warn("[plc] this browser has no BroadcastChannel; the link cable stays unplugged");
})

EM_JS(void, plc_JsLinkPort, (int Open), {
    var link = Module.plcLink;
    if (!link) return;
    link.open = !!Open;
    if (!link.open) {
        link.waiting = [];
        link.lost = false;
    }
    link.post("port", { open: link.open });
})

EM_JS(int, plc_JsLinkSeat, (void), {
    var link = Module.plcLink;
    return link ? link.seat : -1;
})

EM_JS(int, plc_JsLinkPartners, (void), {
    var link = Module.plcLink, bits = 0, s;
    if (!link) return 0;
    for (s = 0; s < link.partnerOpen.length; s++)
        if (link.partnerOpen[s]) bits |= 1 << s;
    return bits;
})

EM_JS(void, plc_JsLinkSend, (const uint8_t *Bytes, int Count), {
    var link = Module.plcLink;
    if (link) link.post("data", { bytes: HEAPU8.slice(Bytes, Bytes + Count) });
})

EM_JS(int, plc_JsLinkReceive, (uint8_t *Bytes, uint8_t *Seats, int Max), {
    var link = Module.plcLink, n, i;
    if (!link) return 0;
    n = Math.min(Max, link.waiting.length);
    for (i = 0; i < n; i++) {
        HEAPU8[Bytes + i] = link.waiting[i].value;
        HEAPU8[Seats + i] = link.waiting[i].seat;
    }
    link.waiting.splice(0, n);
    return n;
})

EM_JS(int, plc_JsLinkLost, (void), {
    var link = Module.plcLink, lost;
    if (!link) return 0;
    lost = link.lost;
    link.lost = false;
    return lost ? 1 : 0;
})

void    plc__PlatformLinkPlug(bool Loopback)                    { plc_JsLinkPlug(Loopback ? 1 : 0); }
void    plc__PlatformLinkPort(bool Open)                        { plc_JsLinkPort(Open ? 1 : 0); }
int     plc__PlatformLinkSeat(void)                             { return plc_JsLinkSeat(); }
uint8_t plc__PlatformLinkPartners(void)                         { return (uint8_t)plc_JsLinkPartners(); }
void    plc__PlatformLinkSend(const uint8_t *Bytes, int Count)  { plc_JsLinkSend(Bytes, Count); }
bool    plc__PlatformLinkLost(void)                             { return plc_JsLinkLost() != 0; }

int plc__PlatformLinkReceive(uint8_t *Bytes, uint8_t *Seats, int Max)
{
    return plc_JsLinkReceive(Bytes, Seats, Max);
}
