# uso: python3 tecla.py <tecla_x11> [segundos]  -> la pulsa en la ventana de juego de Vita3K (solo si queda activa)
import sys, time
from Xlib import display, X, XK
from Xlib.ext import xtest
d = display.Display(); root = d.screen().root
NET_ACTIVE = d.intern_atom('_NET_ACTIVE_WINDOW'); NAME = d.intern_atom('_NET_WM_NAME'); UTF8 = d.intern_atom('UTF8_STRING')
def nombre(w):
    try:
        p = w.get_full_property(NAME, UTF8)
        return p.value.decode() if p else (w.get_wm_name() or '')
    except Exception: return ''
def buscar(w):
    for c in w.query_tree().children:
        if '| OpenGL |' in nombre(c): return c
        r = buscar(c)
        if r: return r
    return None
w = buscar(root)
if not w: print("sin ventana"); sys.exit(1)
w.set_input_focus(X.RevertToParent, X.CurrentTime); w.raise_window(); d.sync(); time.sleep(0.3)
act = root.get_full_property(NET_ACTIVE, X.AnyPropertyType)
aw = d.create_resource_object('window', act.value[0]) if act else None
if not aw or '| OpenGL |' not in nombre(aw) and aw.id != w.id:
    # activar via mensaje al gestor de ventanas
    from Xlib.protocol import event
    ev = event.ClientMessage(window=w, client_type=NET_ACTIVE, data=(32, [1, X.CurrentTime, 0, 0, 0]))
    root.send_event(ev, event_mask=X.SubstructureRedirectMask | X.SubstructureNotifyMask); d.sync(); time.sleep(0.4)
    act = root.get_full_property(NET_ACTIVE, X.AnyPropertyType)
    aw = d.create_resource_object('window', act.value[0]) if act else None
    if not aw or (aw.id != w.id and '| OpenGL |' not in nombre(aw)):
        print("la ventana activa no es Vita3K: no pulso"); sys.exit(2)
kc = d.keysym_to_keycode(XK.string_to_keysym(sys.argv[1]))
dur = float(sys.argv[2]) if len(sys.argv) > 2 else 0.12
xtest.fake_input(d, X.KeyPress, kc); d.sync(); time.sleep(dur); xtest.fake_input(d, X.KeyRelease, kc); d.sync()
print("pulsada", sys.argv[1])
