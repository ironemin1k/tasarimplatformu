# Far Atölyesi: Blender side panel (3D view > N panel > Far) for building headlamps:
# pick an outline family and move its sliders, add/remove part groups and set each group's
# part type, light function, count, position, size and angle; random, next, blend, check, export.
bl_info = {
    "name": "Far Atölyesi",
    "author": "Valtorre araç stüdyosu",
    "version": (1, 0, 0),
    "blender": (4, 2, 0),
    "location": "3B Görünüm > Yan panel (N) > Far",
    "description": "Far kabuğu şekilleri ve ayarlanabilir iç parçalar (projektör, çanak, hücre, LED, kristal, şerit, bıçak, çip)",
    "category": "Add Mesh",
}

import bpy, json, os, traceback
from bpy.props import (StringProperty, IntProperty, FloatProperty, BoolProperty, EnumProperty,
                       CollectionProperty, PointerProperty)
from bpy.types import PropertyGroup, Operator, Panel, UIList

from . import atolye as A
from . import sekiller as SK
from . import parcalar as PC

_busy = False


def _upd(self, context):
    s = context.scene.far
    if s.canli and not _busy:
        rebuild(context, check=False)


def _upd_family(self, context):
    global _busy
    s = context.scene.far
    if _busy:
        return
    _busy = True
    try:
        for k, v in SK.default_shape(s.aile).items():
            if k != 'aile':
                setattr(s, 'p_' + k, v)
    finally:
        _busy = False
    _upd(self, context)


class FAR_Grup(PropertyGroup):
    tip: EnumProperty(name='Parça', items=[(t, PC.TYPE_NAMES[t], '') for t in PC.TYPES], update=_upd)
    islev: EnumProperty(name='Işık', items=[(f, PC.FUNC_NAMES[f], '') for f in PC.FUNCS], update=_upd)
    duzen: EnumProperty(name='Dizilim', items=[(d, A.LAYOUT_NAMES[d], '') for d in A.LAYOUTS], update=_upd)
    adet: IntProperty(name='Adet', default=3, min=1, max=80, update=_upd)
    satir: IntProperty(name='Satır', default=1, min=1, max=4, update=_upd)
    bas: FloatProperty(name='Başlangıç', default=0.1, min=0.0, max=1.0, subtype='FACTOR', update=_upd)
    son: FloatProperty(name='Bitiş', default=0.9, min=0.0, max=1.0, subtype='FACTOR', update=_upd)
    kayma: FloatProperty(name='Yana kayma', default=0.0, min=-1.0, max=1.0, update=_upd,
                         description='Orta çizgiden yukarı ya da aşağı kaydırır (-1..1, sığan alana göre)')
    boy: FloatProperty(name='Boy', default=0.008, min=0.0015, max=0.2, precision=4, unit='LENGTH', update=_upd)
    aci: FloatProperty(name='Açı', default=0.0, min=-180.0, max=180.0, update=_upd, description='Derece; çizgiye göre döndürür')
    ic: FloatProperty(name='Kenardan içeri', default=0.013, min=0.009, max=0.05, precision=4, unit='LENGTH', update=_upd)
    pod: IntProperty(name='Hangi parça', default=0, min=0, max=1, update=_upd, description='İki parçalı farlarda 0 ya da 1')
    stil: IntProperty(name='Stil', default=0, min=0, max=3, update=_upd)


def _param_props():
    ann = {}
    for k, (a, b, label) in SK.PARAMS.items():
        if k == 'kenar_sayisi':
            ann['p_' + k] = IntProperty(name=label, default=6, min=4, max=6, step=2, update=_upd)
        else:
            lo = a - abs(b - a) * 0.25 if k not in ('uc_yuvarlak',) else 0.15
            hi = b + abs(b - a) * 0.25 if k not in ('uc_yuvarlak',) else 1.0
            ann['p_' + k] = FloatProperty(name=label, default=(a + b) / 2, min=lo, max=hi, precision=3, update=_upd)
    return ann


class FAR_Ayar(PropertyGroup):
    __annotations__ = dict(
        aile=EnumProperty(name='Şekil', items=[(f, SK.FAMILY_NAMES[f], '') for f in SK.FAMILIES], update=_upd_family),
        kacis=FloatProperty(name='Yana kaçış', default=0.08, min=0.0, max=0.18, precision=3, update=_upd,
                            description='Dış ucun arkaya, yana doğru ne kadar kaçtığı (m)'),
        kavis=FloatProperty(name='Dikey kavis', default=1.2, min=0.0, max=2.5, update=_upd),
        derinlik=FloatProperty(name='Derinlik', default=0.15, min=0.10, max=0.22, precision=3, unit='LENGTH', update=_upd),
        kaplama=EnumProperty(name='İç kaplama', items=[(f, A.FINISH_NAMES[f], '') for f in A.FINISHES], update=_upd),
        baski=FloatProperty(name='Cam kenar baskısı', default=0.005, min=0.0025, max=0.0065, precision=4, unit='LENGTH', update=_upd),
        led_renk=EnumProperty(name='LED rengi', items=[('soguk', 'Soğuk beyaz', ''), ('notr', 'Nötr beyaz', ''), ('sicak', 'Sıcak beyaz', '')], default='notr', update=_upd),
        tohum=IntProperty(name='Tohum', default=1, min=0),
        ailede_kal=BoolProperty(name='Şekilde kal', default=False, description='Rastgele düğmesi şekil ailesini değiştirmesin'),
        mix_a=IntProperty(name='A', default=4, min=0), mix_b=IntProperty(name='B', default=9, min=0),
        mix_t=FloatProperty(name='Oran', default=0.5, min=0.0, max=1.0, subtype='FACTOR'),
        canli=BoolProperty(name='Canlı', default=True, description='Her ayarda farı yeniden kur'),
        sadece_kabuk=BoolProperty(name='Sadece kabuk', default=False, update=_upd, description='İçi boş: cam, kasa, yuva'),
        yuva_goster=BoolProperty(name='Yuvayı göster', default=False, update=_upd),
        cikti=StringProperty(name='Çıktı klasörü', default='//far_cikti/', subtype='DIR_PATH'),
        gruplar=CollectionProperty(type=FAR_Grup),
        aktif=IntProperty(default=0),
        durum=StringProperty(default=''),
        **_param_props())


# ------------------------------------------------------------------ spec <-> panel
def spec_from_props(s):
    shape = {'aile': s.aile}
    for k in SK.FAMILY_PARAMS[s.aile]:
        shape[k] = getattr(s, 'p_' + k)
    spec = {'tohum': s.tohum, 'sekil': shape, 'kacis': s.kacis, 'kavis': s.kavis, 'derinlik': s.derinlik,
            'kaplama': s.kaplama, 'baski': s.baski, 'led_renk': s.led_renk, 'gruplar': []}
    for g in s.gruplar:
        spec['gruplar'].append({k: getattr(g, k) for k in A.GROUP_KEYS})
    return spec


def props_from_spec(s, spec):
    global _busy
    _busy = True
    try:
        s.aile = spec['sekil']['aile']
        for k, v in spec['sekil'].items():
            if k != 'aile' and hasattr(s, 'p_' + k):
                setattr(s, 'p_' + k, v)
        for k in ('kacis', 'kavis', 'derinlik', 'kaplama', 'baski', 'led_renk'):
            if k in spec: setattr(s, k, spec[k])
        s.gruplar.clear()
        for gd in spec.get('gruplar', []):
            g = s.gruplar.add()
            for k in A.GROUP_KEYS:
                if k in gd:
                    v = gd[k]
                    if k in ('adet', 'satir', 'pod', 'stil'): v = int(v)
                    setattr(g, k, v)
        s.aktif = 0
    finally:
        _busy = False


def remove_old():
    for name in ('Far', 'Far_Yuva', 'Far_Panel'):
        c = bpy.data.collections.get(name)
        if c:
            for o in list(c.objects): bpy.data.objects.remove(o, do_unlink=True)
            bpy.data.collections.remove(c)
    for me in list(bpy.data.meshes):
        if me.users == 0: bpy.data.meshes.remove(me)


def rebuild(context, check=False):
    global _busy
    s = context.scene.far
    if _busy:
        return None
    _busy = True
    try:
        remove_old()
        spec = spec_from_props(s)
        lamp, col, bcol, objs, bay, res = A.build_lamp(spec, name='Far', shell_only=s.sadece_kabuk, with_check=check)
        bcol.hide_viewport = not s.yuva_goster
        txt = f"{res['parca']} parça yerleşti"
        if res['sigmayan']: txt += f", {res['sigmayan']} parça sığmadı"
        if check:
            txt += f" | kesişme {res['cross']}, açık kenar {res['open']}, en yakın {res['min_gap_mm']} mm, {res['tris']} üçgen"
        s.durum = txt
        return lamp, col, bcol, res
    except ValueError:
        s.durum = 'Bu ayarlarla şekil kendini kesiyor; bir sürgüyü geri al'
    except Exception as ex:
        s.durum = 'Hata: ' + repr(ex)[:120]
        traceback.print_exc()
    finally:
        _busy = False
    return None


# ------------------------------------------------------------------ operators
class FAR_OT_kur(Operator):
    bl_idname = 'far.kur'; bl_label = 'Farı kur'; bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        rebuild(context); return {'FINISHED'}


class FAR_OT_kontrol(Operator):
    bl_idname = 'far.kontrol'; bl_label = 'Kesişme kontrolü'
    def execute(self, context):
        rebuild(context, check=True); self.report({'INFO'}, context.scene.far.durum); return {'FINISHED'}


class FAR_OT_rastgele(Operator):
    bl_idname = 'far.rastgele'; bl_label = 'Rastgele'; bl_options = {'REGISTER', 'UNDO'}
    adim: IntProperty(default=0)
    def execute(self, context):
        s = context.scene.far
        s.tohum = max(0, s.tohum + self.adim)
        spec = A.random_spec(s.tohum, s.aile if s.ailede_kal else None)
        props_from_spec(s, spec); rebuild(context); return {'FINISHED'}


class FAR_OT_karistir(Operator):
    bl_idname = 'far.karistir'; bl_label = 'Karıştır'; bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        s = context.scene.far
        spec = A.mix_specs(A.random_spec(s.mix_a), A.random_spec(s.mix_b), round(s.mix_t, 3))
        props_from_spec(s, spec); rebuild(context); return {'FINISHED'}


class FAR_OT_grup_ekle(Operator):
    bl_idname = 'far.grup_ekle'; bl_label = 'Grup ekle'; bl_options = {'REGISTER', 'UNDO'}
    tip: EnumProperty(items=[(t, PC.TYPE_NAMES[t], '') for t in PC.TYPES])
    def execute(self, context):
        global _busy
        s = context.scene.far
        _busy = True
        try:
            g = s.gruplar.add()
            g.tip = self.tip
            a, b = PC.SIZE_RANGE[self.tip]; g.boy = (a + b) / 2
            g.islev = {'cip': 'sinyal', 'kanat': 'yok', 'projektor': 'kisa', 'canak': 'kisa', 'hucre': 'kisa', 'matris': 'uzun'}.get(self.tip, 'drl')
            g.adet = {'projektor': 2, 'canak': 2, 'serit': 1, 'halka': 1}.get(self.tip, 5)
            if self.tip == 'serit': g.duzen = 'kenar'; g.bas, g.son = 0.0, 0.5
            s.aktif = len(s.gruplar) - 1
        finally:
            _busy = False
        rebuild(context); return {'FINISHED'}


class FAR_OT_grup_sil(Operator):
    bl_idname = 'far.grup_sil'; bl_label = 'Grubu sil'; bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        s = context.scene.far
        if 0 <= s.aktif < len(s.gruplar):
            s.gruplar.remove(s.aktif); s.aktif = max(0, s.aktif - 1)
        rebuild(context); return {'FINISHED'}


class FAR_OT_grup_tasi(Operator):
    bl_idname = 'far.grup_tasi'; bl_label = 'Grubu taşı'; bl_options = {'REGISTER', 'UNDO'}
    yon: IntProperty(default=-1)
    def execute(self, context):
        s = context.scene.far
        j = s.aktif + self.yon
        if 0 <= j < len(s.gruplar):
            s.gruplar.move(s.aktif, j); s.aktif = j
        rebuild(context); return {'FINISHED'}


class FAR_OT_grup_cogalt(Operator):
    bl_idname = 'far.grup_cogalt'; bl_label = 'Grubu çoğalt'; bl_options = {'REGISTER', 'UNDO'}
    def execute(self, context):
        global _busy
        s = context.scene.far
        if not (0 <= s.aktif < len(s.gruplar)): return {'CANCELLED'}
        src = {k: getattr(s.gruplar[s.aktif], k) for k in A.GROUP_KEYS}
        _busy = True
        try:
            g = s.gruplar.add()
            for k, v in src.items(): setattr(g, k, v)
            s.aktif = len(s.gruplar) - 1
        finally:
            _busy = False
        rebuild(context); return {'FINISHED'}


class FAR_OT_disa_aktar(Operator):
    bl_idname = 'far.disa_aktar'; bl_label = 'Dışa aktar (glb + yuva + json)'
    def execute(self, context):
        s = context.scene.far
        out = bpy.path.abspath(s.cikti)
        os.makedirs(out, exist_ok=True)
        r = rebuild(context, check=True)
        if not r:
            self.report({'ERROR'}, s.durum); return {'CANCELLED'}
        lamp, col, bcol, res = r
        stem = f"far_{s.aile}_{s.tohum:04d}" + ('_kabuk' if s.sadece_kabuk else '')
        A.export(lamp, col, bcol, out, stem, res, shell_only=s.sadece_kabuk)
        self.report({'INFO'}, f'{stem} kaydedildi: {out}')
        return {'FINISHED'}


class FAR_OT_json_kaydet(Operator):
    bl_idname = 'far.json_kaydet'; bl_label = 'Ayarları kaydet (json)'
    filepath: StringProperty(subtype='FILE_PATH', default='far.json')
    def invoke(self, context, event):
        context.window_manager.fileselect_add(self); return {'RUNNING_MODAL'}
    def execute(self, context):
        json.dump(spec_from_props(context.scene.far), open(self.filepath, 'w'), indent=1, ensure_ascii=False)
        return {'FINISHED'}


class FAR_OT_json_yukle(Operator):
    bl_idname = 'far.json_yukle'; bl_label = 'Ayar yükle (json)'
    filepath: StringProperty(subtype='FILE_PATH')
    def invoke(self, context, event):
        context.window_manager.fileselect_add(self); return {'RUNNING_MODAL'}
    def execute(self, context):
        spec = json.load(open(self.filepath))
        spec = spec.get('spec', spec)
        props_from_spec(context.scene.far, spec); rebuild(context); return {'FINISHED'}


# ------------------------------------------------------------------ UI
class FAR_UL_gruplar(UIList):
    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        row = layout.row(align=True)
        row.label(text=f"{PC.TYPE_NAMES[item.tip]}", icon='LIGHT')
        row.label(text=f"{PC.FUNC_NAMES[item.islev]} · {item.adet}")


class FAR_PT_ana(Panel):
    bl_space_type = 'VIEW_3D'; bl_region_type = 'UI'; bl_category = 'Far'; bl_label = 'Far Atölyesi'

    def draw(self, context):
        s = context.scene.far
        L = self.layout
        row = L.row(align=True)
        row.operator('far.rastgele', text='', icon='TRIA_LEFT').adim = -1
        op = row.operator('far.rastgele', text='Rastgele', icon='FILE_REFRESH'); op.adim = 0
        row.operator('far.rastgele', text='', icon='TRIA_RIGHT').adim = 1
        row = L.row(align=True); row.prop(s, 'tohum'); row.prop(s, 'ailede_kal', toggle=True)
        row = L.row(align=True); row.prop(s, 'canli', toggle=True); row.prop(s, 'sadece_kabuk', toggle=True); row.prop(s, 'yuva_goster', toggle=True)
        L.operator('far.kur', icon='MESH_CUBE')
        if s.durum:
            box = L.box(); box.label(text=s.durum[:90])


class FAR_PT_sekil(Panel):
    bl_space_type = 'VIEW_3D'; bl_region_type = 'UI'; bl_category = 'Far'; bl_label = 'Şekil'; bl_parent_id = 'FAR_PT_ana'

    def draw(self, context):
        s = context.scene.far
        L = self.layout
        L.prop(s, 'aile')
        col = L.column(align=True)
        for k in SK.FAMILY_PARAMS[s.aile]:
            col.prop(s, 'p_' + k)
        col = L.column(align=True)
        col.prop(s, 'kacis'); col.prop(s, 'kavis'); col.prop(s, 'derinlik')
        L.prop(s, 'kaplama'); L.prop(s, 'baski'); L.prop(s, 'led_renk')


class FAR_PT_parcalar(Panel):
    bl_space_type = 'VIEW_3D'; bl_region_type = 'UI'; bl_category = 'Far'; bl_label = 'İç parçalar'; bl_parent_id = 'FAR_PT_ana'

    def draw(self, context):
        s = context.scene.far
        L = self.layout
        row = L.row()
        row.template_list('FAR_UL_gruplar', '', s, 'gruplar', s, 'aktif', rows=5)
        col = row.column(align=True)
        col.operator_menu_enum('far.grup_ekle', 'tip', text='', icon='ADD')
        col.operator('far.grup_sil', text='', icon='REMOVE')
        col.operator('far.grup_cogalt', text='', icon='DUPLICATE')
        col.separator()
        col.operator('far.grup_tasi', text='', icon='TRIA_UP').yon = -1
        col.operator('far.grup_tasi', text='', icon='TRIA_DOWN').yon = 1
        if 0 <= s.aktif < len(s.gruplar):
            g = s.gruplar[s.aktif]
            box = L.box()
            box.prop(g, 'tip'); box.prop(g, 'islev'); box.prop(g, 'duzen')
            c = box.column(align=True)
            c.prop(g, 'adet')
            if g.duzen == 'sira': c.prop(g, 'satir')
            c.prop(g, 'bas'); c.prop(g, 'son')
            if g.duzen != 'kenar': c.prop(g, 'kayma')
            else: c.prop(g, 'ic')
            c.prop(g, 'boy', text=f"Boy ({PC.SIZE_MEANING[g.tip]})")
            c.prop(g, 'aci')
            styles = PC.STYLES[g.tip]
            c.prop(g, 'stil', text=f"Stil: {styles[min(g.stil, len(styles) - 1)]}")
            c.prop(g, 'pod')
        L.label(text='Üstteki grup önce yerleşir; sığmayan parça küçülür ya da atlanır.')


class FAR_PT_disa(Panel):
    bl_space_type = 'VIEW_3D'; bl_region_type = 'UI'; bl_category = 'Far'; bl_label = 'Karıştır ve dışa aktar'; bl_parent_id = 'FAR_PT_ana'

    def draw(self, context):
        s = context.scene.far
        L = self.layout
        row = L.row(align=True); row.prop(s, 'mix_a'); row.prop(s, 'mix_b')
        L.prop(s, 'mix_t'); L.operator('far.karistir', icon='SHADERFX')
        L.separator()
        L.operator('far.kontrol', icon='CHECKMARK')
        L.prop(s, 'cikti'); L.operator('far.disa_aktar', icon='EXPORT')
        row = L.row(align=True); row.operator('far.json_kaydet', icon='FILE_TICK'); row.operator('far.json_yukle', icon='FILE_FOLDER')


CLASSES = [FAR_Grup, FAR_Ayar, FAR_OT_kur, FAR_OT_kontrol, FAR_OT_rastgele, FAR_OT_karistir, FAR_OT_grup_ekle,
           FAR_OT_grup_sil, FAR_OT_grup_tasi, FAR_OT_grup_cogalt, FAR_OT_disa_aktar, FAR_OT_json_kaydet, FAR_OT_json_yukle,
           FAR_UL_gruplar, FAR_PT_ana, FAR_PT_sekil, FAR_PT_parcalar, FAR_PT_disa]


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)
    bpy.types.Scene.far = PointerProperty(type=FAR_Ayar)


def unregister():
    del bpy.types.Scene.far
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)
