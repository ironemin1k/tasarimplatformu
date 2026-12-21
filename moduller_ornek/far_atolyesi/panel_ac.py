# Blender'da Scripting sekmesinde bu dosyayı açıp "Run Script" deyin: Far paneli kurulum yapmadan açılır
# (3B görünümde N tuşu > Far sekmesi). Kalıcı kurmak için far_atolyesi.zip'i
# Edit > Preferences > Add-ons > Install from Disk ile kurun.
import bpy, os, sys, importlib
try:
    here = os.path.dirname(bpy.path.abspath(bpy.context.space_data.text.filepath))
except Exception:
    here = os.path.dirname(os.path.abspath(__file__))
if here not in sys.path:
    sys.path.insert(0, here)
import far_atolyesi
try:
    far_atolyesi.unregister()
except Exception:
    pass
for m in ('lib_mesh', 'sekiller', 'parcalar', 'atolye'):
    importlib.reload(importlib.import_module('far_atolyesi.' + m))
importlib.reload(far_atolyesi)
far_atolyesi.register()
print('Far Atölyesi açıldı: 3B görünüm > N > Far')
