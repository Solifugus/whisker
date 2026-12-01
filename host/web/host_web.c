/*
 * The substrate contract, in a browser (design.md §5k).
 *
 * host/linux/host.h is the seam: a window you write SVG to with a row range,
 * and events in. This implements exactly that over HTTP, so a program written
 * against it -- edit.c, demo.c, input.c -- runs in any browser by linking
 * this file instead of host_sdl.c, and neither it nor whisker knows.
 *
 *     out   every document is sent to every page subscribed to /events, as a
 *           Server-Sent Event: "y0 y1 w h <svg ...>". The page draws it into
 *           an image and copies ONLY rows y0..y1 onto a canvas the size of
 *           the device -- the board's banded repaint, kept by the page, so a
 *           clipped document paints its rows over what was there exactly as
 *           /w0 does.
 *     in    the page POSTs events to /ev, a line each: "D x y [mods]",
 *           "M x y", "U x y", "W x y d", "K key", "T text", "R x y" (a
 *           context menu asked for, §5s), "P text" (pasted), "X" (draw it
 *           all again).
 *     clip  what the program copies goes to every page as "C text". Text is
 *           escaped both ways, \n for a line break and \\ for a backslash,
 *           so that a line is still one line. A page may read the clipboard
 *           only when it is pasted into, so a paste comes to the host as
 *           "P", which keeps it and turns it into Ctrl-V (§5s rule 7).
 *
 * Seats (§5ab): a page's /events connection is its seat, a slot below
 * WH_SEATS, which the host tells it ("S n") once the program serves seats;
 * it posts to /ev?s=n from then on, and a post naming no seat is dropped.
 * A seated page says its size ("Z w h", in CSS pixels, so a phone's text is
 * its own size) and that it is still there ("Y", every two seconds); one not
 * heard from in six seconds is gone, and one hidden for good says so ("G",
 * a beacon) and is gone at once (§5ab step 2). A
 * program that calls wh_seats(1) hears each seat JOIN and GONE and sends a
 * document to one of them with wh_to; one that does not sees every page as
 * the same screen, as below.
 *
 * Plain HTTP both ways: no WebSocket handshake, no library, no thread. One
 * poll() over the sockets, run whenever the program polls or waits. A page
 * that connects late is sent every document since the last full one, and the
 * program is asked to draw everything again (WH_EXPOSE), whichever it heeds.
 *
 * Text is the page's to get right: whisker lays out a character as half its
 * font size wide (§2.1), a browser's monospace is wider, and the page sets
 * letter-spacing so the two agree -- the host making its renderer match the
 * one whisker was written for, which is a host's job (§2.8).
 */
#include "host.h"
#include "net.h"                         /* POSIX or Winsock (§5au step 2) */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

/* Slots below WH_SEATS hold event streams, and a stream's slot is its seat
   (§5ab); the rest are for the short requests -- a POST, the page -- so
   that sixteen seats still leave room for their own events. */
#define MAXC (WH_SEATS + 16)

static const char PAGE[] =
"<!doctype html><html><head><meta charset=utf-8>"
"<meta name=viewport content='width=device-width,initial-scale=1'>"
/* whisker's icon (§5ak): the SDL host's drawing, as SVG */
"<link rel=icon href=\"data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E"
"%3Crect width='64' height='64' rx='14' fill='%232a6b8f'/%3E"
"%3Cg stroke='white' stroke-width='3' stroke-linecap='round'%3E"
"%3Cpath d='M24 33L5 25M24 36L4 36M24 39L5 47M40 33L59 25M40 36L60 36M40 39L59 47'/%3E%3C/g%3E"
"%3Ccircle cx='32' cy='35' r='5' fill='%23a05c24'/%3E%3C/svg%3E\">"
"<title>whisker</title><style>"
"html,body{margin:0;height:100%;background:#000}"
"canvas{display:block;margin:auto;max-width:100vw;max-height:100vh;touch-action:none;outline:none}"
/* a window after the first (§5af): a panel over the page -- a title bar to
   drag it by, a close button, its canvas */
".win{position:fixed;background:#1b2433;border:1px solid #567;box-shadow:0 4px 18px #000a}"
".bar{height:26px;line-height:26px;padding:0 8px;color:#dde;font:14px sans-serif;cursor:move;user-select:none;display:flex}"
".bar span{flex:1}.bar b{cursor:pointer;padding:0 6px}"
"</style></head><body><canvas id=c tabindex=0></canvas><script>\n"
"const c=document.getElementById('c'),g=c.getContext('2d');\n"
"const V={0:{c,g,W:0,H:0}};let top9=10;\n"
"let chain=Promise.resolve(),sent=Promise.resolve(),drawn=0,seat=-1,gen=0,es=null;\n"
/* a seat's posts name it and its generation, so a page that lost its seat
   cannot speak for whoever has the number now */
/* the key this page was opened with (§5as), carried on everything it asks */
"const KEY=new URLSearchParams(location.search).get('k')||'',KQ=KEY?'k='+encodeURIComponent(KEY):'';\n"
"const keyed=u=>KQ&&u[0]=='/'&&u[1]!='/'?u+(u.includes('?')?'&':'?')+KQ:u;\n"
"const url=(w)=>{const q=[];if(seat>=0)q.push('s='+seat,'g='+gen);if(w)q.push('w='+w);if(KQ)q.push(KQ);return '/ev'+(q.length?'?'+q.join('&'):'');};\n"
/* whisker's advance is half the font size; make the browser's monospace
   agree -- and keep runs of spaces, which an SVG collapses and /w0 does not
   (§5v: measured, xml:space on the root did nothing in Chrome; this does) */
"g.font='100px monospace';\n"
"const ls=(0.5-g.measureText('M').width/100).toFixed(4);\n"
"const STYLE='<style>text{font-family:monospace;letter-spacing:'+ls+'em;white-space:pre}</style>';\n"
/* an SVG drawn as an image may load nothing from outside itself, so each
   image is fetched once, kept as a data URL, and written into the SVG */
"const IMG={};\n"
"function inline(svg){\n"
"  const hrefs=[...svg.matchAll(/<image href=\"([^\"]+)\"/g)].map(m=>m[1]).filter(u=>!(u in IMG));\n"
"  return Promise.all(hrefs.map(u=>fetch(keyed(u)).then(r=>r.blob()).then(b=>new Promise(ok=>{\n"
"    const f=new FileReader(); f.onload=()=>{IMG[u]=f.result;ok();}; f.onerror=()=>{IMG[u]='';ok();}; f.readAsDataURL(b);}))\n"
"    .catch(()=>{IMG[u]='';}))).then(()=>svg.replace(/<image href=\"([^\"]+)\"/g,(m,u)=>'<image href=\"'+(IMG[u]||u)+'\"'));\n"
"}\n"
"function draw(n,y0,y1,w,h,svg){\n"
"  svg=svg.replace('<svg ','<svg xmlns=\"http://www.w3.org/2000/svg\" ')\n"
"         .replace(/^(<svg[^>]*>)/,'$1'+STYLE);\n"
"  chain=chain.then(()=>inline(svg)).then(svg=>new Promise(done=>{\n"
"    const img=new Image();\n"
"    img.onload=()=>{\n"
"      const v=V[n];if(!v){done();return;}\n"
"      if(v.W!==w||v.H!==h){v.c.width=v.W=w;v.c.height=v.H=h;}\n"
"      let a=y0,b=y1; if(b<=a){a=0;b=h;}\n"
"      v.g.drawImage(img,0,a,w,b-a,0,a,w,b-a); drawn++; done();\n"
"    };\n"
"    img.onerror=()=>done();\n"
"    img.src='data:image/svg+xml;charset=utf-8,'+encodeURIComponent(svg);\n"
"  }));\n"
"}\n"
/* what the program copied (§5s), escaped -- \n a line break, \\ a
   backslash -- onto the system clipboard where the browser lets a page
   write it: a secure origin, or failing that the old way, or a warning */
"const unesc=t=>t.replace(/\\\\(.)/g,(m,ch)=>ch==='n'?'\\n':ch);\n"
"const esc=t=>t.replace(/\\\\/g,'\\\\\\\\').replace(/\\r/g,'').replace(/\\n/g,'\\\\n');\n"
"let clip=null,copied=null;\n"
"function copy(t){\n"
"  clip=t;\n"
"  const old=()=>{const a=document.createElement('textarea');a.value=t;document.body.appendChild(a);\n"
"    a.select();let r=false;try{r=document.execCommand('copy');}catch(x){}a.remove();c.focus();\n"
"    copied=r?'execCommand':'refused';if(!r)console.warn('whisker: the browser would not take the copy');};\n"
"  if(navigator.clipboard&&navigator.clipboard.writeText)\n"
"    navigator.clipboard.writeText(t).then(()=>{copied='clipboard';},old);\n"
"  else old();\n"
"}\n"
"const size=()=>{if(seat>=0)send('Z '+innerWidth+' '+innerHeight);};\n"
"let rz=0;addEventListener('resize',()=>{clearTimeout(rz);rz=setTimeout(size,200);});\n"
"setInterval(()=>{if(seat>=0)send('Y');},2000);\n"
"addEventListener('pagehide',()=>{if(seat>=0)navigator.sendBeacon(url(),'G');});\n"
/* a hidden tab's timers are throttled, so its seat goes quiet and is
   dropped; seated again while hidden it would only be dropped again --
   so it stays away until it is looked at */
/* who this page says it is (§5al): a name kept for the tab -- a reload comes
   back as the same viewer, two tabs are two -- so a program that keeps a
   viewer's caret and view (the code editor) finds them again */
"let vid='';try{vid=sessionStorage.getItem('whisker-viewer')||'';if(!vid){vid='page-'+Math.random().toString(36).slice(2,12);sessionStorage.setItem('whisker-viewer',vid);}}catch(x){}\n"
"function connect(){es=new EventSource(keyed('/events'+(vid?'?v='+vid:'')));\n"
/* a stream (re)opened is sent every window still open: a panel from
   before it is one whose closing this page may have missed */
"es.onopen=()=>{for(const n of Object.keys(V))if(+n)unpanel(+n);};\n"
"es.onmessage=e=>{\n"
"  if(e.data.startsWith('S ')){const v=e.data.split(' ');seat=+v[1];gen=+v[2];\n"
"    if(document.hidden){es.close();es=null;seat=-1;return;}size();return;}\n"
"  if(e.data.startsWith('C ')){copy(unesc(e.data.slice(2)));return;}\n"
"  if(e.data.startsWith('O ')){const v=e.data.split(' ');panel(+v[1],+v[2],+v[3],v.slice(4).join(' '));return;}\n"
"  if(e.data.startsWith('Q ')){unpanel(+e.data.slice(2));return;}\n"
/* a window's title, and to the front (§5as): 0's is the tab's */
"  if(e.data.startsWith('N ')){const v=e.data.split(' '),n=+v[1],t=v.slice(2).join(' ');if(!n)document.title=t;else if(V[n])V[n].t.textContent=t;return;}\n"
"  if(e.data.startsWith('F ')){const n=+e.data.slice(2);if(n&&V[n])V[n].d.style.zIndex=++top9;return;}\n"
"  const m=/^(?:w(\\d+) )?(\\d+) (\\d+) (\\d+) (\\d+) /.exec(e.data);\n"
"  if(m) draw(+(m[1]||0),+m[2],+m[3],+m[4],+m[5],e.data.slice(m[0].length));\n"
"};}\n"
"document.addEventListener('visibilitychange',()=>{if(!document.hidden&&!es)connect();});\n"
"connect();\n"
/* events, in order: each POST waits for the one before */
"function send(line,w){sent=sent.then(()=>fetch(url(w),{method:'POST',body:line}).catch(()=>{}));}\n"
"/* which finger (§5ad): a mouse is 0, any other pointer its id */\n"
"const fid=e=>e.pointerType==='mouse'?0:1+(e.pointerId%255);\n"
/* the primary button presses; the secondary asks for a context menu, which
   is the platform's contextmenu event -- a right-click, or a long press on a
   phone. A page may read the clipboard only when it is pasted into (§5s).
   A mouse's press goes from mousedown, the only event whose detail counts
   clicks -- a pointerdown's is 0, measured in Chrome 156 -- so a double-
   click is the platform's, timing and all (§5w); a finger's, from
   pointerdown, as a single. A browser follows a tap with a mouse press and
   release of its own, for pages that know only the mouse; the finger's
   were already sent, and these would be a second finger -- a pinch -- so
   any within 800 ms of a touch's last event are not sent (§5ad). A touch
   the platform cancels -- a palm, a system gesture -- lifts, or whisker
   would think the finger still down. Each window's canvas listens for its
   own, and says which window it is (§5af). */
"let touched=0,active=0;\n"
"const KEYS={ArrowLeft:1,ArrowRight:2,Home:3,End:4,Backspace:5,Delete:6,Enter:7,Escape:10,ArrowUp:11,ArrowDown:12,ContextMenu:13,PageUp:14,PageDown:15};\n"
"const MOVES={1:1,2:1,3:1,4:1,11:1,12:1,14:1,15:1};\n"
"function attach(cv,n){\n"
"  const S=(l)=>send(l,n);\n"
"  const pt=e=>{const r=cv.getBoundingClientRect(),v=V[n];\n"
"    return Math.floor((e.clientX-r.left)*v.W/r.width)+' '+Math.floor((e.clientY-r.top)*v.H/r.height);};\n"
"  cv.addEventListener('pointerdown',e=>{active=n;if(e.button!==0)return;cv.focus();cv.setPointerCapture(e.pointerId);\n"
"    if(e.pointerType!=='mouse'){touched=Date.now();S('D '+pt(e)+' '+((e.shiftKey?256:0)|(e.pointerType==='touch'?2048:0))+' 1 '+fid(e));}});\n"
"  cv.addEventListener('mousedown',e=>{if(e.button===0&&Date.now()-touched>800)S('D '+pt(e)+' '+(e.shiftKey?256:0)+' '+e.detail);});\n"
"  cv.addEventListener('pointermove',e=>{if(e.pointerType==='touch')touched=Date.now();\n"
"    if(e.buttons&1)S('M '+pt(e)+' '+fid(e));\n"
"    else if(e.buttons===0&&e.pointerType!=='touch')S('H '+pt(e));});\n"
"  cv.addEventListener('pointerleave',e=>{if(e.pointerType!=='touch')S('H -1 -1');});\n"
"  cv.addEventListener('pointercancel',e=>{if(e.pointerType!=='mouse'){touched=Date.now();S('U '+pt(e)+' '+fid(e));}});\n"
"  cv.addEventListener('pointerup',e=>{if(e.pointerType==='touch')touched=Date.now();\n"
"    else if(e.pointerType==='mouse'&&Date.now()-touched<800)return;\n"
"    if(e.button===0)S('U '+pt(e)+' '+fid(e));});\n"
"  cv.addEventListener('contextmenu',e=>{e.preventDefault();S('R '+pt(e));});\n"
"  cv.addEventListener('wheel',e=>{e.preventDefault();S('W '+pt(e)+' '+Math.round(e.deltaY));},{passive:false});\n"
/* keys with their modifiers (§5s): Shift only where it means something --
   a key that moves the caret, and a chord -- and a chord a printable key
   with Ctrl (or Command) or Alt, lower-case. Ctrl-V is left to the
   browser, whose paste event brings the text. And a browser keeps some
   chords for itself and never gives them to a page, whatever it does
   with keydown -- Ctrl-T, Ctrl-W, Ctrl-N, their Shift forms, Ctrl-Tab
   (Matthew, 2026-11-16: Ctrl-W closed the browser's tab, and the three
   whisker tabs in it). A program that binds one gives an Alt one too. */
"  cv.addEventListener('keydown',e=>{\n"
"    const ctl=e.ctrlKey||e.metaKey;\n"
"    let k=KEYS[e.key],m=(ctl?0x200:0)|(e.altKey?0x400:0);\n"
"    if(e.key==='Tab')k=e.shiftKey?9:8;\n"
"    if(e.key==='F10'&&e.shiftKey)k=13;\n"
"    if(!k&&m&&e.key.length===1&&e.key>' '&&e.key<='~'){\n"
"      if(ctl&&!e.altKey&&e.key.toLowerCase()==='v')return;\n"
"      k=e.key.toLowerCase().charCodeAt(0);\n"
"    }\n"
"    if(k){\n"
"      if(e.shiftKey&&(m||MOVES[k]))m|=0x100;\n"
"      if(k===13)m=0;\n"
"      e.preventDefault();S('K '+(k|m));return;\n"
"    }\n"
"    if([...e.key].length===1&&!m){e.preventDefault();S('T '+e.key);}\n"
"  });\n"
"}\n"
"attach(c,0);\n"
"document.addEventListener('paste',e=>{const t=e.clipboardData&&e.clipboardData.getData('text');\n"
"  e.preventDefault();if(t)send('P '+esc(t),active);});\n"
/* a window as a panel (§5af): dragged by its bar, raised by a press, closed
   by its button -- the program's to obey or not (WH_CLOSE) */
"function panel(n,w,h,title){\n"
"  if(V[n])unpanel(n);\n"
"  const d=document.createElement('div');d.className='win';d.style.left=(40+30*n)+'px';d.style.top=(40+30*n)+'px';d.style.zIndex=++top9;\n"
"  const bar=document.createElement('div');bar.className='bar';\n"
"  const t=document.createElement('span');t.textContent=title;const x=document.createElement('b');x.textContent='×';x.title='close';\n"
"  bar.appendChild(t);bar.appendChild(x);\n"
"  const cv=document.createElement('canvas');cv.tabIndex=0;cv.width=w;cv.height=h;\n"
"  d.appendChild(bar);d.appendChild(cv);document.body.appendChild(d);\n"
"  V[n]={c:cv,g:cv.getContext('2d'),W:w,H:h,d,t};\n"
"  d.addEventListener('pointerdown',()=>{d.style.zIndex=++top9;},true);\n"
"  x.addEventListener('pointerdown',e=>{e.stopPropagation();});\n"
"  x.addEventListener('click',()=>send('C',n));\n"
"  let ox=0,oy=0,dragging=false;\n"
"  bar.addEventListener('pointerdown',e=>{if(e.target===x)return;dragging=true;bar.setPointerCapture(e.pointerId);ox=e.clientX-d.offsetLeft;oy=e.clientY-d.offsetTop;});\n"
"  bar.addEventListener('pointermove',e=>{if(dragging){d.style.left=(e.clientX-ox)+'px';d.style.top=(e.clientY-oy)+'px';}});\n"
"  bar.addEventListener('pointerup',()=>{dragging=false;});\n"
"  attach(cv,n);cv.focus();active=n;\n"
"}\n"
"function unpanel(n){const v=V[n];if(!v||!n)return;v.d.remove();delete V[n];if(active===n){active=0;c.focus();}}\n"
"window.whisker={send,seat:()=>seat,canvas:c,panel:n=>V[n]&&V[n].c,panels:()=>Object.keys(V).map(Number),drawn:()=>drawn,idle:()=>chain,images:()=>Object.keys(IMG).filter(k=>IMG[k]).length,\n"
"  clip:()=>clip,copied:()=>copied};\n"
"c.focus();\n"
"</script></body></html>\n";

typedef struct {
	int  fd;
	int  sub;                /* subscribed to /events */
	int  w, h;               /* a seat's screen, once it says (§5ab step 2), or 0 */
	unsigned gen;            /* which joining of this seat: its posts must say it */
	long last;               /* when it was last heard from, in ms */
	char req[65536];         /* a paste comes in one line: room for tens of KB */
	int  skip;               /* a duplex line too long for req: passed over to its end */
	int  connecting;         /* a display being dialled, not yet answered (§5am) */
	char who[64];            /* who its viewer says it is, from ?v= (§5al), or "" */
	int  caps;               /* what its screen says it draws (§5am), or -1: it did not say */
	int  duplex;             /* the wire on this one connection, both ways (§5am) */
	int  dialled;            /* the connection this program made to its display (§5am) */
	int  got;
} client_t;

static struct {
	int       lfd, w, h, y0, y1, open;
	client_t  c[MAXC];
	char     *doc;           /* the document being written */
	int       dlen, dcap;
	char     *log;           /* every message since the last full document */
	int       llen, lcap;
	wh_event_t q[64];
	int       qh, qt;
	int       seats, to;     /* serving seats (§5ab); the seat wh_to named, or -1 */
	unsigned  gen;           /* joinings so far, to number the next */
	int       on;            /* the window documents go to (§5af), or -1: nowhere,
	                            wh_on having named one that is not open */
	int       wlast;         /* the window last opened: the next takes the next
	                            number free after it, not the lowest */
	struct { int open, w, h; char title[64]; } win[8];   /* 0 is wh_open's */
	char      key[68];       /* what every request must carry, or "" (§5as) */
	char      display[256];  /* WHISKER_DISPLAY, a screen to dial (§5am), or "" */
	long      dlast;         /* when it was last dialled */
	char     *clip[WH_SEATS];  /* each seat's clipboard: the last it copied or
	                            pasted -- one for all let one viewer's paste
	                            put in another's text (fourth read) */
	int       clen[WH_SEATS];
	int       pseat;         /* the seat of the event wh_poll gave last */
} S;

static void grow(char **b, int *cap, int need)
{
	if (need <= *cap) return;
	while (*cap < need) *cap = *cap ? *cap * 2 : 8192;
	*b = realloc(*b, (size_t)*cap);
}

static long now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, 0);
	return (long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

static void push(const wh_event_t *e)
{
	int nt = (S.qt + 1) % 64, held = (S.qt - S.qh + 64) % 64;
	/* full: drop, as a busy panel would -- but a seat's coming and going
	   has eight places kept for it, since a lost GONE is a person owned for
	   ever, and a lost JOIN a screen nobody draws */
	if (nt == S.qh) return;
	/* a pointer moving again, before the program saw it move: the one
	   event, where it is now -- a flood of motion from one seat must not
	   crowd out another's keys (fourth read) */
	if (held > 0 && (e->kind == WH_HOVER || e->kind == WH_MOVE)) {
		wh_event_t *l = &S.q[(S.qt + 63) % 64];
		if (l->kind == e->kind && l->seat == e->seat && l->win == e->win && l->finger == e->finger) {
			*l = *e;
			return;
		}
	}
	if (held >= 56 && e->kind != WH_JOIN && e->kind != WH_GONE) return;
	S.q[S.qt] = *e;
	S.qt = nt;
}

static int send_all(int fd, const char *b, int n);
static int send_str(int fd, const char *t) { return send_all(fd, t, (int)strlen(t)); }

static int send_all(int fd, const char *b, int n)
{
	while (n > 0) {
		int k = (int)send(fd, b, n, MSG_NOSIGNAL);
		if (k <= 0) return -1;
		b += k; n -= (int)k;
	}
	return 0;
}

static void drop(int i)
{
	if (S.c[i].sub && S.seats) {            /* a seat goes (§5ab) */
		wh_event_t e;
		memset(&e, 0, sizeof e);
		e.kind = WH_GONE;
		e.seat = i;
		push(&e);
	}
	net_close(S.c[i].fd);
	S.c[i].fd = -1;
	S.c[i].sub = 0;
	S.c[i].got = 0;
	S.c[i].w = S.c[i].h = 0;
	S.c[i].who[0] = '\0';
	S.c[i].caps = -1;
	S.c[i].duplex = 0;
	S.c[i].dialled = 0;
	S.c[i].skip = 0;
	S.c[i].connecting = 0;
}

/*
 * One or more messages, "data: X\n\n" as an HTTP stream carries them, to a
 * screen: as they are, or on a duplex connection as plain lines, "X\n"
 * (§5am) -- the same messages, without the event stream's dress.
 */
static int emit(int i, const char *m, int n)
{
	int fd = S.c[i].fd;
	if (!S.c[i].duplex) return send_all(fd, m, n);
	while (n > 0) {
		int e = 6;
		if (n < 8 || memcmp(m, "data: ", 6) != 0) return -1;
		while (e + 1 < n && !(m[e] == '\n' && m[e + 1] == '\n')) e++;
		if (e + 1 >= n) return -1;
		if (send_all(fd, m + 6, e - 6) < 0 || send_all(fd, "\n", 1) < 0) return -1;
		m += e + 2;
		n -= e + 2;
	}
	return 0;
}

/* The clipboard's text, kept: the host's copy of what the page has. */
static void keep(int seat, const char *t, int n)
{
	if (seat < 0 || seat >= WH_SEATS) seat = 0;
	free(S.clip[seat]);
	S.clip[seat] = (char *)malloc((size_t)n + 1);
	S.clen[seat] = 0;
	if (S.clip[seat] == 0) return;
	memcpy(S.clip[seat], t, (size_t)n);
	S.clip[seat][n] = '\0';
	S.clen[seat] = n;
}

/* One line of /ev: a pointer, a key, text, a paste, or "draw it all again". */
static void event_line(const char *l, int seat, int win)
{
	wh_event_t e;
	memset(&e, 0, sizeof e);
	e.seat = (seat < 0) ? 0 : seat;      /* a seatless page is the one screen */
	e.win = win;                            /* which window (§5af) */
	switch (l[0]) {
	case 'D': e.kind = WH_PRESS;   sscanf(l + 1, "%d %d %d %d %d", &e.x, &e.y, &e.key, &e.d, &e.finger); break;
	case 'R': e.kind = WH_MENU;    sscanf(l + 1, "%d %d", &e.x, &e.y); break;
	case 'P': {
		/* pasted: unescaped into the host's clipboard, then Ctrl-V */
		const char *p = l + ((l[1] == ' ') ? 2 : 1);
		char *t = (char *)malloc(strlen(p) + 1);
		int n = 0;
		if (t == 0) return;
		for (; *p != '\0' && *p != '\r'; p++) {
			if (*p == '\\' && p[1] != '\0') { p++; t[n++] = (*p == 'n') ? '\n' : *p; }
			else t[n++] = *p;
		}
		keep(e.seat, t, n);
		free(t);
		e.kind = WH_KEY;
		e.key = 'v' | WH_MOD_CTRL;
		break;
	}
	case 'M': e.kind = WH_MOVE;    sscanf(l + 1, "%d %d %d", &e.x, &e.y, &e.finger); break;
	case 'H': e.kind = WH_HOVER;   sscanf(l + 1, "%d %d", &e.x, &e.y); break;   /* §5aa */
	case 'U': e.kind = WH_RELEASE; sscanf(l + 1, "%d %d %d", &e.x, &e.y, &e.finger); break;
	case 'W': e.kind = WH_WHEEL;   sscanf(l + 1, "%d %d %d", &e.x, &e.y, &e.d); break;
	case 'K': e.kind = WH_KEY;     sscanf(l + 1, "%d", &e.key); break;
	case 'X': e.kind = WH_EXPOSE;  break;
	case 'C':                               /* a window's close button (§5af) */
		if (win <= 0) return;
		e.kind = WH_CLOSE;
		break;
	case 'Y': return;                       /* still here: heard, in respond */
	case 'G':                               /* hidden for good (§5ab step 2) */
		if (S.seats && seat >= 0 && seat < WH_SEATS && S.c[seat].fd >= 0) drop(seat);
		return;
	case 'Z':                               /* the seat's size */
		if (!S.seats || seat < 0 || seat >= WH_SEATS) return;
		sscanf(l + 1, "%d %d", &e.x, &e.y);
		if (e.x < 160 || e.y < 120 || e.x > 4096 || e.y > 4096) return;
		S.c[seat].w = e.x; S.c[seat].h = e.y;
		e.kind = WH_SIZE;
		push(&e);
		return;
	case 'T': {
		int i = 0;
		e.kind = WH_TEXT;
		l += (l[1] == ' ') ? 2 : 1;
		while (l[i] != '\0' && l[i] != '\n' && l[i] != '\r' && i < (int)sizeof e.text - 1) {
			e.text[i] = l[i];
			i++;
		}
		e.text[i] = '\0';
		break;
	}
	default: return;
	}
	/* a finger's number is the page's, so untrusted: 0 the mouse, any
	   other folded into 1..255, never onto the mouse's 0 */
	if (e.finger != 0) e.finger = 1 + (int)(((unsigned)e.finger - 1u) % 255u);
	{
		/* a point on the seat's own screen, when it has said its size;
		   and a hover at -1,-1 is the pointer leaving, not a point */
		int bw = S.w, bh = S.h;
		if (S.seats && seat >= 0 && seat < WH_SEATS && S.c[seat].w > 0) { bw = S.c[seat].w; bh = S.c[seat].h; }
		if (win > 0) { bw = S.win[win].w; bh = S.win[win].h; }      /* a window its own size */
		if (e.kind != WH_EXPOSE && e.kind != WH_KEY && e.kind != WH_TEXT &&
		    !(e.kind == WH_HOVER && e.x == -1 && e.y == -1) &&
		    (e.x < 0 || e.y < 0 || e.x >= bw || e.y >= bh)) return;
	}
	push(&e);
}

/* The characters of a viewer's name (§5al), from `v` to the first that is
   not one: never proof of anything, only a name to find what was theirs. */
static void name_of(char *who, int cap, const char *v)
{
	int k = 0;
	if (v != 0)
		for (; k < cap - 1 && ((*v >= 'a' && *v <= 'z') || (*v >= 'A' && *v <= 'Z') ||
		                       (*v >= '0' && *v <= '9') || *v == '-' || *v == '_' || *v == '.'); v++)
			who[k++] = *v;
	who[k] = '\0';
}

/*
 * Connection i becomes a screen: moved to a seat's slot below WH_SEATS
 * (none free: refused), named, told its seat, sent the windows open -- and
 * a seatless program's picture so far -- and the program told it is here.
 * `q` holds its name ("v=") and `caps` what it draws, -1 unsaid; `head` is
 * the HTTP response for a stream, or 0 for a duplex connection (§5am),
 * whose seat is the connection and whose messages are plain lines.
 */
/*
 * Whether a request's query, or a duplex screen's first line, carries the
 * key (§5as): k=<key> after '?', '&' or a space, compared without stopping
 * at the first difference. With no key, everything does.
 */
static int keyed(const char *q)
{
	size_t n = strlen(S.key);
	if (n == 0) return 1;
	for (const char *p = q; (p = strstr(p, "k=")) != 0; p += 2) {
		const char *v = p + 2;
		unsigned d = 0;
		size_t i;
		if (p == q || (p[-1] != '?' && p[-1] != '&' && p[-1] != ' ')) continue;
		for (i = 0; i < n && v[i] != '\0'; i++) d |= (unsigned char)(v[i] ^ S.key[i]);
		if (i < n || (v[n] != '\0' && v[n] != '&' && v[n] != ' ' && v[n] != '\r' && v[n] != '\n')) d |= 1;
		if (d == 0) return 1;
	}
	return 0;
}

/* A title as a message carries it: one line, at most 63 bytes, never
   empty -- a control character a space, a byte not part of a whole UTF-8
   character '?', and cut between characters. */
static void title_of(char *t, const char *title)
{
	const unsigned char *src = (const unsigned char *)((title && *title) ? title : "whisker");
	int k = 0;
	while (*src != '\0') {
		int n = *src < 0x80 ? 1 : (*src & 0xE0) == 0xC0 && *src >= 0xC2 ? 2 : (*src & 0xF0) == 0xE0 ? 3 :
		        (*src & 0xF8) == 0xF0 ? 4 : 0, j = 1;
		while (n > 1 && j < n && (src[j] & 0xC0) == 0x80) j++;
		if (n == 0 || j < n) n = -1;            /* not a whole character: one '?' */
		if (k + (n < 0 ? 1 : n) > 63) break;
		if (n < 0) { t[k++] = '?'; src++; continue; }
		if (n == 1) t[k++] = (*src < 0x20 || *src == 0x7F) ? ' ' : (char)*src;
		else for (int q = 0; q < n; q++) t[k++] = (char)src[q];
		src += n;
	}
	t[k] = '\0';
}

static int subscribe(int i, const char *q, int caps, const char *head)
{
	client_t *c = &S.c[i];
	wh_event_t e;
	char sn[48];
	const char *v;
	int j;
	for (j = 0; j < WH_SEATS && S.c[j].fd >= 0; j++) ;
	if (j == WH_SEATS) {
		if (head) send_str(c->fd, "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		else send_str(c->fd, "E no room: sixteen screens already\n");
		drop(i);
		return -1;
	}
	if (j != i) {
		S.c[j] = *c;
		S.c[i].fd = -1; S.c[i].sub = 0; S.c[i].got = 0; S.c[i].w = S.c[i].h = 0;
		S.c[i].caps = -1; S.c[i].duplex = 0; S.c[i].dialled = 0;
		i = j;
		c = &S.c[j];
	}
	v = strstr(q, "?v=");
	if (v == 0) v = strstr(q, "&v=");
	if (v == 0) v = strstr(q, " v=");
	name_of(c->who, (int)sizeof c->who, v ? v + 3 : 0);
	c->caps = (caps >= 0) ? caps : -1;
	c->duplex = (head == 0);
	c->gen = ++S.gen;
	if (head) send_all(c->fd, head, (int)strlen(head));
	if (S.seats)                            /* its seat, and which joining of it */
		emit(i, sn, snprintf(sn, sizeof sn, "data: S %d %u\n\n", i, c->gen));
	{                                       /* window 0's title (§5as) */
		char o[96];
		emit(i, o, snprintf(o, sizeof o, "data: N 0 %s\n\n", S.win[0].title));
	}
	for (int k = 1; k < 8; k++)             /* the windows already open (§5af) */
		if (S.win[k].open) {
			char o[128];
			emit(i, o, snprintf(o, sizeof o, "data: O %d %d %d %s\n\n",
			                    k, S.win[k].w, S.win[k].h, S.win[k].title));
		}
	if (!S.seats && S.llen > 0) emit(i, S.log, S.llen);
	c->sub = 1;
	if (head) c->got = 0;
	c->last = now_ms();
	memset(&e, 0, sizeof e);
	e.kind = S.seats ? WH_JOIN : WH_EXPOSE;
	e.seat = i;
	push(&e);
	for (int k = 1; !S.seats && k < 8; k++)  /* and each drawn again for it */
		if (S.win[k].open) { e.win = k; push(&e); }
	return i;
}

/* A duplex screen's lines (§5am): each an event line of the wire's, for
   window 0 or, prefixed "w<n> ", window n; the connection is the seat. */
static void lines_of(int i)
{
	client_t *c = &S.c[i];
	char *p = c->req, *nl;
	c->last = now_ms();
	while ((nl = memchr(p, '\n', (size_t)(c->got - (p - c->req)))) != 0) {
		int win = 0;
		char *l = p;
		/* the program behind: the rest waits here, and while it waits this
		   connection is not read -- TCP holds the screen back, rather than
		   its events being dropped (fourth read) */
		if ((S.qt - S.qh + 64) % 64 >= 48) break;
		*nl = '\0';
		if (c->skip) { c->skip = 0; p = nl + 1; continue; }   /* the end of one too long */
		if (nl > l && nl[-1] == '\r') nl[-1] = '\0';
		if (l[0] == 'w' && l[1] >= '0' && l[1] <= '9') {
			win = atoi(l + 1);
			l = strchr(l, ' ');
			l = l ? l + 1 : nl;
		}
		p = nl + 1;
		if (win >= 0 && win < 8 && S.win[win].open && *l != '\0') {
			if (l[0] == 'G' && l[1] == '\0') { drop(i); return; }
			event_line(l, S.seats ? i : 0, win);
		}
		if (S.c[i].fd < 0) return;
	}
	c->got -= (int)(p - c->req);
	memmove(c->req, p, (size_t)c->got);
	c->req[c->got] = '\0';
	/* a line longer than the buffer: passed over to its end, said on
	   stderr -- the seat stays (it was dropped) */
	if (c->got >= (int)sizeof c->req - 1 && memchr(c->req, '\n', (size_t)c->got) == 0) {
		fprintf(stderr, "whisker-web: seat %d sent a line over %d bytes: passed over\n", i, (int)sizeof c->req - 1);
		c->got = 0;
		c->req[0] = '\0';
		c->skip = 1;
	}
}

static void respond(int i)
{
	client_t *c = &S.c[i];
	char *end = strstr(c->req, "\r\n\r\n");
	char method[8], path[512];
	int len = 0, head;
	const char *cl;

	if (end == 0) return;                   /* headers not all here yet */
	if (sscanf(c->req, "%7s %511s", method, path) != 2) { drop(i); return; }
	head = (int)(end + 4 - c->req);
	if ((cl = strstr(c->req, "Content-Length:")) != 0 || (cl = strstr(c->req, "content-length:")) != 0) {
		/* a length that does not fit what is left of the buffer is a lie,
		   or more than any event needs: either way, no answer */
		long l = strtol(cl + 15, 0, 10);
		if (l < 0 || l > (long)sizeof c->req - 1 - head) { drop(i); return; }
		len = (int)l;
	}
	if (c->got < head + len) return;        /* body not all here */
	if (!keyed(path)) {                     /* nothing for a request without the key (§5as) */
		send_str(c->fd, "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		drop(i);
		return;
	}

	if (strcmp(method, "POST") == 0 && (strcmp(path, "/ev") == 0 || strncmp(path, "/ev?", 4) == 0)) {
		char *p = end + 4, *stop = p + len;
		const char *sp = strstr(path, "s="), *g = strstr(path, "g="), *wp = strstr(path, "w=");
		int seat = sp ? atoi(sp + 2) : -1;
		unsigned gen = g ? (unsigned)strtoul(g + 2, 0, 10) : 0;
		int win = wp ? atoi(wp + 2) : 0;
		*stop = '\0';
		/* a window that is open, or the first (§5af) */
		if (win < 0 || win >= 8 || !S.win[win].open) p = stop;
		/* serving seats, an event is from a screen that is here -- the same
		   joining of it, not a page that once had its number -- or nothing;
		   not serving them, every page is the one screen, 0 */
		if (!S.seats) seat = 0;
		else if (seat < 0 || seat >= WH_SEATS || S.c[seat].fd < 0 || !S.c[seat].sub ||
		         S.c[seat].gen != gen || S.c[seat].duplex) p = stop;   /* a duplex seat speaks
		                                                                    only on its own line (§5am) */
		else if (S.seats) S.c[seat].last = now_ms();     /* heard from */
		while (p < stop) {
			char *nl = strchr(p, '\n');
			if (nl) *nl = '\0';
			event_line(p, seat, win);
			if (!nl) break;
			p = nl + 1;
			if (S.seats && S.c[seat].fd < 0) break;   /* gone (G): nothing after it is its */
		}
		send_str(c->fd, "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
		drop(i);
	} else if (strncmp(path, "/events", 7) == 0 && (path[7] == '\0' || path[7] == '?')) {
		static const char H[] = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n"
		                        "Cache-Control: no-cache\r\nConnection: keep-alive\r\n\r\n";
		const char *cq = strstr(path, "?c=");
		if (cq == 0) cq = strstr(path, "&c=");
		subscribe(i, path, cq ? atoi(cq + 3) : -1, H);
	} else if (strncmp(path, "/static/", 8) == 0) {
		/* Files a page's images name (§5r): from WHISKER_STATIC, or ./static,
		   by a plain name -- no '/', no "..", nothing above the folder. */
		const char *dir = getenv("WHISKER_STATIC");
		char *name = path + 8, *qm = strchr(name, '?');
		if (qm != 0) *qm = '\0';               /* the key's query is not the file's name (§5as) */
		const char *type = strstr(name, ".svg") ? "image/svg+xml"
		                 : strstr(name, ".png") ? "image/png"
		                 : (strstr(name, ".jpg") || strstr(name, ".jpeg")) ? "image/jpeg"
		                 : strstr(name, ".gif") ? "image/gif" : 0;
		char file[768], h[160];
		FILE *f = 0;
		long len = 0;
		if (type != 0 && name[0] != '\0' && strchr(name, '/') == 0 && strstr(name, "..") == 0) {
			snprintf(file, sizeof file, "%s/%s", dir ? dir : "static", name);
			f = fopen(file, "rb");
		}
		if (f == 0) {
			send_str(c->fd, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		} else {
			char buf[4096];
			size_t k;
			fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
			snprintf(h, sizeof h, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\n"
			         "Content-Length: %ld\r\nConnection: close\r\n\r\n", type, len);
			send_str(c->fd, h);
			while ((k = fread(buf, 1, sizeof buf, f)) > 0) send_all(c->fd, buf, (int)k);
			fclose(f);
		}
		drop(i);
	} else if (strcmp(path, "/") == 0 || strncmp(path, "/?", 2) == 0) {   /* with its key (§5as) */
		char h[160];
		int n = snprintf(h, sizeof h, "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
		                 "Content-Length: %d\r\nConnection: close\r\n\r\n", (int)sizeof PAGE - 1);
		send_all(c->fd, h, n);
		send_all(c->fd, PAGE, (int)sizeof PAGE - 1);
		drop(i);
	} else {
		send_str(c->fd, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
		drop(i);
	}
}

/* Accept, read, answer: everything the network has for us, waiting up to ms. */
static void service(int ms)
{
	net_pollfd p[MAXC + 1];
	int n = 0, idx[MAXC + 1];

	/* a seat not heard from in six seconds has gone (§5ab step 2): a
	   locked phone, a tab in the background cache -- its connection may
	   stay open for ever, so silence is the only sign */
	if (S.seats) {
		long t = now_ms();
		for (int i = 0; i < MAXC; i++)
			if (S.c[i].fd >= 0 && S.c[i].sub && !S.c[i].duplex && t - S.c[i].last > 6000) drop(i);
	}
	/* a connection that is not yet a screen -- a request, a display being
	   dialled or not yet answering -- and silent five seconds is dropped:
	   sixteen idle sockets held every slot, and no page could load (fourth
	   read) */
	{
		long t = now_ms();
		for (int i = WH_SEATS; i < MAXC; i++)
			if (S.c[i].fd >= 0 && !S.c[i].sub && t - S.c[i].last > 5000) drop(i);
	}
	/* lines a duplex screen sent while the program was behind (lines_of) */
	for (int i = 0; i < MAXC; i++)
		if (S.c[i].fd >= 0 && S.c[i].duplex && S.c[i].got > 0 && memchr(S.c[i].req, '\n', (size_t)S.c[i].got))
			lines_of(i);
	/* a display this program dials (§5am): again every three seconds while
	   it is not there -- gone, it may come back */
	if (S.display[0] != '\0' && now_ms() - S.dlast >= 3000) {
		int there = 0;
		for (int i = 0; i < MAXC; i++) if (S.c[i].fd >= 0 && S.c[i].dialled) there = 1;
		S.dlast = now_ms();
		if (!there) {
			char host[256], *colon;
			struct addrinfo hints, *ai = 0, *a;
			int fd = -1, i;
			snprintf(host, sizeof host, "%s", S.display);
			colon = strrchr(host, ':');
			if (colon != 0) {
				*colon = '\0';
				memset(&hints, 0, sizeof hints);
				hints.ai_family = AF_UNSPEC;
				hints.ai_socktype = SOCK_STREAM;
				if (getaddrinfo(host[0] ? host : "127.0.0.1", colon + 1, &hints, &ai) == 0) {
					/* without waiting: a display that is away (a laptop asleep)
					   held connect() -- and every screen -- for minutes; the
					   poll below finishes it (fourth read) */
					for (a = ai; a != 0 && fd < 0; a = a->ai_next) {
						fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
						if (fd >= 0) net_nonblock(fd, 1);
						if (fd >= 0 && connect(fd, a->ai_addr, (int)a->ai_addrlen) != 0 && !net_pending()) {
							net_close(fd); fd = -1;
						}
					}
					freeaddrinfo(ai);
				}
			}
			for (i = WH_SEATS; fd >= 0 && i < MAXC && S.c[i].fd >= 0; i++) ;
			if (fd >= 0 && i < MAXC) {          /* the screen speaks first: its WHISKER line */
				int one = 1;
				net_sndtimeo(fd, 1000);
				setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, (const void *)&one, sizeof one);   /* a half-open one ends */
				S.c[i].fd = fd; S.c[i].sub = 0; S.c[i].got = 0; S.c[i].dialled = 1;
				S.c[i].caps = -1; S.c[i].duplex = 0; S.c[i].who[0] = '\0';
				S.c[i].connecting = 1; S.c[i].skip = 0; S.c[i].last = now_ms();
			} else if (fd >= 0) net_close(fd);
		}
	}
	p[n].fd = S.lfd; p[n].events = POLLIN; idx[n] = -1; n++;
	for (int i = 0; i < MAXC; i++)
		if (S.c[i].fd >= 0) {
			p[n].fd = S.c[i].fd;
			p[n].events = S.c[i].connecting ? POLLOUT
			            : (S.c[i].got >= (int)sizeof S.c[i].req - 1 ||
			               (S.c[i].duplex && (S.qt - S.qh + 64) % 64 >= 48)) ? 0 : POLLIN;
			idx[n] = i; n++;
		}
	if (net_poll(p, n, ms) <= 0) return;

	if (p[0].revents & POLLIN) {
		int fd = (int)accept(S.lfd, 0, 0);
		if (fd >= 0) {
			int i;
			net_sndtimeo(fd, 1000);
			/* a new request starts above the seats; a stream moves down */
			for (i = WH_SEATS; i < MAXC && S.c[i].fd >= 0; i++) ;
			if (i == MAXC) net_close(fd);
			else {
				S.c[i].fd = fd; S.c[i].sub = 0; S.c[i].got = 0; S.c[i].caps = -1; S.c[i].duplex = 0; S.c[i].dialled = 0;
				S.c[i].who[0] = '\0'; S.c[i].skip = 0; S.c[i].connecting = 0; S.c[i].last = now_ms();
			}
		}
	}
	for (int k = 1; k < n; k++) {
		int i = idx[k];
		client_t *c = &S.c[i];
		int r;
		if (c->connecting) {                   /* the dial answered, or failed */
			int err = 0;
			socklen_t el = sizeof err;
			if (!(p[k].revents & (POLLOUT | POLLHUP | POLLERR))) continue;
			if (getsockopt(c->fd, SOL_SOCKET, SO_ERROR, (void *)&err, &el) != 0 || err != 0) { drop(i); continue; }
			net_nonblock(c->fd, 0);
			c->connecting = 0;
			c->last = now_ms();
			continue;
		}
		if (!(p[k].revents & (POLLIN | POLLHUP | POLLERR))) continue;
		if (c->got >= (int)sizeof c->req - 1) { drop(i); continue; }   /* full, and hung up */
		r = (int)recv(c->fd, c->req + c->got, (int)(sizeof c->req - 1 - (size_t)c->got), 0);
		if (r <= 0) { drop(i); continue; }
		if (!c->sub) c->last = now_ms();
		if (c->sub && !c->duplex) continue;  /* a stream's screen says nothing more on it */
		c->got += (int)r;
		c->req[c->got] = '\0';
		if (c->duplex) { lines_of(i); continue; }
		if (c->got >= 8 && memcmp(c->req, "WHISKER ", 8) == 0) {
			/* the wire on one connection (§5am): its first line says who and
			   what it draws -- "WHISKER 1 v=<name> caps=<n>" -- then lines */
			char *nl = memchr(c->req, '\n', (size_t)c->got), first[200];
			const char *cp;
			int rest, j;
			if (nl == 0) { if (c->got >= (int)sizeof c->req - 1) drop(i); continue; }
			snprintf(first, sizeof first, "%.*s", (int)(nl - c->req), c->req);
			/* a screen that came to us says the key; a display this
			   program dialled was its own choice (§5as) */
			if (!c->dialled && !keyed(first)) {
				send_str(c->fd, "E key\n");
				drop(i);
				continue;
			}
			cp = strstr(first, " caps=");
			rest = c->got - (int)(nl + 1 - c->req);
			memmove(c->req, nl + 1, (size_t)rest);
			c->got = rest;
			c->req[rest] = '\0';
			j = subscribe(i, first, cp ? atoi(cp + 6) : -1, 0);
			if (j >= 0 && S.c[j].got > 0) lines_of(j);
			continue;
		}
		respond(i);
		if (S.c[i].fd >= 0 && S.c[i].got >= (int)sizeof c->req - 1) drop(i);
	}
}

int wh_open(int w, int h, int scale, const char *title)
{
	struct sockaddr_in a;
	const char *port = getenv("WHISKER_PORT");
	int one = 1;

	(void)scale;
	memset(&S, 0, sizeof S);
	for (int i = 0; i < MAXC; i++) S.c[i].fd = -1;
	S.w = w; S.h = h;
	if (net_start() != 0) { fprintf(stderr, "whisker-web: no sockets\n"); return -1; }
	S.lfd = (int)socket(AF_INET, SOCK_STREAM, 0);
	if (S.lfd < 0) { perror("whisker-web: socket"); return -1; }
#ifdef _WIN32
	/* Windows' SO_REUSEADDR lets another program take the port from under
	   us; what POSIX's means -- a restart rebinds at once -- is the default
	   there, and this keeps the port ours (§5au) */
	setsockopt(S.lfd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const void *)&one, sizeof one);
#else
	setsockopt(S.lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	/* this machine only, unless told (§5al, D25): plain HTTP carries no
	   secret, so a screen elsewhere comes through an SSH tunnel -- or the
	   person opens the network on purpose, WHISKER_LISTEN=0.0.0.0 */
	{
		const char *at = getenv("WHISKER_LISTEN");
		if (at == NULL || inet_pton(AF_INET, at, &a.sin_addr) != 1) a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	}
	a.sin_port = htons((uint16_t)(port ? atoi(port) : 8090));
	if (bind(S.lfd, (struct sockaddr *)&a, sizeof a) < 0 || listen(S.lfd, 8) < 0) {
		perror("whisker-web: bind");
		return -1;
	}
	/* a key (§5as): WHISKER_KEY's, or -- listening beyond this machine --
	   128 random bits; on loopback with none set, none, as before */
	{
		const char *k = getenv("WHISKER_KEY");
		int ok = (k != NULL && *k != '\0' && strlen(k) < sizeof S.key);
		for (const char *q = k; ok && *q != '\0'; q++)
			if (!((*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') ||
			      *q == '-' || *q == '_')) ok = 0;
		if (k != NULL && *k != '\0' && !ok) {
			fprintf(stderr, "whisker-web: WHISKER_KEY is letters, digits, - and _, at most 67\n");
			return -1;
		}
		if (ok) snprintf(S.key, sizeof S.key, "%s", k);
		else if (a.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) {
			unsigned char r[16];
			if (net_random(r, sizeof r) != 0) {
				fprintf(stderr, "whisker-web: no random key, so not listening on the network\n");
				return -1;
			}
			for (int j = 0; j < 16; j++) snprintf(S.key + 2 * j, 3, "%02x", r[j]);
		}
	}
	{
		char ip[32];
		inet_ntop(AF_INET, &a.sin_addr, ip, sizeof ip);
		fprintf(stderr, "whisker-web: %s, %dx%d, at http://%s:%d/%s%s%s\n", title ? title : "whisker", w, h,
		        ip, port ? atoi(port) : 8090, S.key[0] ? "?k=" : "", S.key,
		        a.sin_addr.s_addr == htonl(INADDR_LOOPBACK) ? "  (this machine only: WHISKER_LISTEN=0.0.0.0 opens the network)" : "");
	}
	S.open = 1;
	S.win[0].open = 1; S.win[0].w = w; S.win[0].h = h;   /* window 0, wh_open's (§5af) */
	title_of(S.win[0].title, title);
	{
		/* a screen to dial as well (§5am): whisker-client --listen, here or
		   through ssh -R; dialled at the first poll, again if it goes */
		const char *d = getenv("WHISKER_DISPLAY");
		if (d != 0) snprintf(S.display, sizeof S.display, "%s", d);
		S.dlast = -100000;
		if (S.display[0]) fprintf(stderr, "whisker-web: showing on %s as well\n", S.display);
	}
	return 0;
}

void wh_clip(int y0, int y1) { S.y0 = y0; S.y1 = y1; }

/* Serve seats (§5ab): every page already here joins now. */
void wh_seats(int on)
{
	S.seats = on;
	S.to = -1;
	for (int i = 0; on && i < MAXC; i++)
		if (S.c[i].fd >= 0 && S.c[i].sub) {
			wh_event_t e;
			char sn[48];
			S.c[i].last = now_ms();
			emit(i, sn, snprintf(sn, sizeof sn, "data: S %d %u\n\n", i, S.c[i].gen));
			memset(&e, 0, sizeof e);
			e.kind = WH_JOIN;
			e.seat = i;
			push(&e);
		}
}

void wh_to(int seat) { S.to = seat; }

/* A message to every page there is: a window opening or closing. */
static void to_all(const char *m, int n)
{
	for (int i = 0; i < MAXC; i++)
		if (S.c[i].fd >= 0 && S.c[i].sub && emit(i, m, n) < 0) drop(i);
}

/* Windows (§5af): each a panel in the page, opened on every page there is
   and on every page that comes later. */
int wh_window(int w, int h, const char *title)
{
	char m[160];
	int i, k = 0;
	/* round from the last number given, so a number just closed is the
	   last to be given again: a page's events and documents still on
	   their way for the old window find no window, not a new one */
	for (k = 1; k <= 7; k++) {
		i = (S.wlast + k - 1) % 7 + 1;
		if (!S.win[i].open) break;
	}
	if (k > 7 || w < 1 || h < 1 || w > 4096 || h > 4096) return -1;
	S.wlast = i;
	S.win[i].open = 1; S.win[i].w = w; S.win[i].h = h;
	title_of(S.win[i].title, title);
	to_all(m, snprintf(m, sizeof m, "data: O %d %d %d %s\n\n", i, w, h, S.win[i].title));
	return i;
}

/* A window's title, changed, and to the front (§5as): to every screen, and
   the title kept for one that joins later. */
void wh_title(int win, const char *title)
{
	char m[96];
	if (win < 0 || win >= 8 || !S.win[win].open) return;
	title_of(S.win[win].title, title);
	to_all(m, snprintf(m, sizeof m, "data: N %d %s\n\n", win, S.win[win].title));
}

void wh_raise(int win)
{
	char m[32];
	if (win < 0 || win >= 8 || !S.win[win].open) return;
	to_all(m, snprintf(m, sizeof m, "data: F %d\n\n", win));
}

void wh_window_close(int win)
{
	char m[32];
	if (win <= 0 || win >= 8 || !S.win[win].open) return;
	S.win[win].open = 0;
	if (S.on == win) S.on = -1;             /* its documents go nowhere now */
	to_all(m, snprintf(m, sizeof m, "data: Q %d\n\n", win));
}

/* The documents after this go to window `win` -- or, not open, nowhere. */
void wh_on(int win) { S.on = (win >= 0 && win < 8 && S.win[win].open) ? win : -1; }

/* Whether a page is one the next message goes to. */
static int aimed(int i)
{
	return S.c[i].fd >= 0 && S.c[i].sub && (!S.seats || S.to < 0 || S.to == i);
}

/* A browser draws UTF-8, images and clip paths (§5r), and decodes entities,
   so text may hold < > & (§5v). Not opacity yet: the page composites by
   rows onto a canvas, and nothing whisker draws uses it. */
/* What a screen that says nothing is taken to draw: a browser's -- under
   WHISKER_CAPS, a ceiling for every screen if it is set (§5al's stopgap). */
static int caps_ceiling(void)
{
	const char *c = getenv("WHISKER_CAPS");
	int all = WH_CAP_UTF8 | WH_CAP_IMAGE | WH_CAP_CLIP | WH_CAP_OPACITY | WH_CAP_ENTITY;
	return (c != NULL) ? (atoi(c) & all) : all;
}
static int caps_browser(void) { return (WH_CAP_UTF8 | WH_CAP_IMAGE | WH_CAP_CLIP | WH_CAP_ENTITY) & caps_ceiling(); }

/* What seat `seat`'s screen draws (§5am): what it said, or a browser's. */
int wh_seat_caps(int seat)
{
	if (seat < 0 || seat >= WH_SEATS || S.c[seat].fd < 0 || !S.c[seat].sub || S.c[seat].caps < 0)
		return caps_browser();
	return S.c[seat].caps & caps_ceiling();
}

/* What every screen here draws -- for a program that sends them all the
   same picture; with none here, a browser's. */
int wh_caps(void)
{
	int all = caps_browser();
	for (int i = 0; i < WH_SEATS; i++)
		if (S.c[i].fd >= 0 && S.c[i].sub) all &= wh_seat_caps(i);
	return all;
}

/* Who seat `seat` says it is (§5al): its ?v=, or "". */
const char *wh_who(int seat)
{
	if (seat < 0 || seat >= WH_SEATS || S.c[seat].fd < 0 || !S.c[seat].sub) return "";
	return S.c[seat].who;
}

/* Collect a document; at "</svg>" send it, with its rows, to every page. */
void wh_write(const void *bytes, int n)
{
	grow(&S.doc, &S.dcap, S.dlen + n + 1);
	memcpy(S.doc + S.dlen, bytes, (size_t)n);
	S.dlen += n;
	S.doc[S.dlen] = '\0';
	if (S.dlen < 6 || memcmp(S.doc + S.dlen - 6, "</svg>", 6) != 0) return;
	if (S.on < 0) {                         /* to a window that is not open */
		S.dlen = 0;
		S.y0 = S.y1 = 0;
		return;
	}

	{
		char head[64];
		int full = (S.y1 <= S.y0), hn, mn;
		for (int i = 0; i < S.dlen; i++) if (S.doc[i] == '\n' || S.doc[i] == '\r') S.doc[i] = ' ';
		{
			/* the canvas is the document's own size: a seat may have its own */
			int dw = S.w, dh = S.h;
			static const char VB[] = "viewBox=\"0 0 ";
			const char *vb = strstr(S.doc, VB);
			if (vb != 0) sscanf(vb + sizeof VB - 1, "%d %d", &dw, &dh);
			if (S.on != 0)                  /* another window's (§5af) */
				hn = snprintf(head, sizeof head, "data: w%d %d %d %d %d ", S.on, S.y0, S.y1, dw, dh);
			else
				hn = snprintf(head, sizeof head, "data: %d %d %d %d ", S.y0, S.y1, dw, dh);
		}
		mn = hn + S.dlen + 2;
		if (S.on != 0) {
			/* not kept for a late page: it is sent the windows, and the
			   program asked to draw each again */
			char *m = (char *)malloc((size_t)mn);
			if (m != 0) {
				memcpy(m, head, (size_t)hn);
				memcpy(m + hn, S.doc, (size_t)S.dlen);
				memcpy(m + hn + S.dlen, "\n\n", 2);
				for (int i = 0; i < MAXC; i++)
					if (aimed(i) && emit(i, m, mn) < 0) drop(i);
				free(m);
			}
			S.dlen = 0;
			S.y0 = S.y1 = 0;
			return;
		}
		/* a full document: the log starts again -- and serving seats there
		   is none, since a seat that joins is drawn whole by its program */
		if (full || S.seats) S.llen = 0;
		grow(&S.log, &S.lcap, S.llen + mn);
		memcpy(S.log + S.llen, head, (size_t)hn);
		memcpy(S.log + S.llen + hn, S.doc, (size_t)S.dlen);
		memcpy(S.log + S.llen + hn + S.dlen, "\n\n", 2);
		for (int i = 0; i < MAXC; i++)
			if (aimed(i) && emit(i, S.log + S.llen, mn) < 0) drop(i);
		S.llen += mn;
	}
	S.dlen = 0;
	S.y0 = S.y1 = 0;                        /* one-shot, as RV9_SVG_SS_ROWS is */
}

int wh_poll(wh_event_t *out)
{
	service(0);
	if (S.qh == S.qt) { out->kind = WH_NOTHING; return WH_NOTHING; }
	*out = S.q[S.qh];
	S.qh = (S.qh + 1) % 64;
	S.pseat = out->seat;
	return out->kind;
}

void wh_wait(int ms) { if (S.qh == S.qt) service(ms); }

long wh_ms(void) { return now_ms(); }

/* Copy: kept here, and sent to every page to put on the system clipboard,
   escaped so that it is one line of an event. Not added to the log a late
   page is sent: a copy is something that happened, not part of the picture. */
int wh_copy(const char *s, int n)
{
	char *m = (char *)malloc((size_t)n * 2 + 16);
	int k;
	if (m == 0) return -1;
	keep(S.pseat, s, n);          /* the seat whose event the program is answering */
	k = snprintf(m, 16, "data: C ");
	for (int i = 0; i < n; i++) {
		if (s[i] == '\n') { m[k++] = '\\'; m[k++] = 'n'; }
		else if (s[i] == '\\') { m[k++] = '\\'; m[k++] = '\\'; }
		else if (s[i] != '\r') m[k++] = s[i];
	}
	m[k++] = '\n'; m[k++] = '\n';
	for (int i = 0; i < MAXC; i++)
		if (aimed(i) && emit(i, m, k) < 0) drop(i);
	free(m);
	return 0;
}

/* Paste: what the page last pasted, or this program last copied -- whole,
   or -1. */
int wh_paste(char *b, int cap)
{
	int k = (S.pseat >= 0 && S.pseat < WH_SEATS) ? S.pseat : 0;
	if (S.clip[k] == 0 || S.clen[k] == 0 || S.clen[k] >= cap) return -1;
	memcpy(b, S.clip[k], (size_t)S.clen[k] + 1);
	return S.clen[k];
}

void wh_close(void)
{
	if (!S.open) return;
	for (int i = 0; i < MAXC; i++) if (S.c[i].fd >= 0) drop(i);
	net_close(S.lfd);
	free(S.doc); free(S.log);
	for (int i = 0; i < WH_SEATS; i++) free(S.clip[i]);
	S.open = 0;
}
