# Velora GT — gerçek motor çıktıları

Bu görseller üretken görsel modeliyle değil, Valtorre C++ araç üretim motoru
(`vg::assemble`, çalışma zamanında gövde üretimi açık) ve deponun `vk_trace`
ışın izleyicisiyle oluşturuldu. Dış açıların konumu haricinde model geometri veya
malzeme düzenlemesine gidilmedi.

- Katalog sayfası: `tools/cizimler/26_velora_gt.txt` (spor sedan sınıfı 14, sayfa 27).
- Kayıt: `presets/velora_gt.vveh` (yerleşik sayfa ve temel varyantlar).
- LOD 0: 1.326.823 üçgen, 919.970 tepe noktası, 89 parça.
- Render motorunun tüm parçalar dahil sınır kutusu: 4.893 × 2.187 × 1.481 m.
- Çizimdeki nominal gövde ölçüleri: 4.865 × 1.895 × 1.435 m, dingil mesafesi 2.925 m.
- VMesh ihracı yeniden yükleme testi: başarılı; aynı üçgen sayısı.

## Yeniden üretim

```sh
python3 tools/cizim_gom.py
cmake -S . -B build -DVG_BUILD_EDITOR=OFF -DVG_BUILD_KIT_TOOLS=OFF
cmake --build build --target vgcli trace_shot --config Release
mkdir -p renders/velora_gt
build/vgcli valtorre.vkit 'page:Velora GT' 0 /tmp/velora_gt
build/trace_shot valtorre.vkit presets/velora_gt.vveh renders/velora_gt/velora_ frs 960 540 --spp 12 --sky road --lights
build/trace_shot valtorre.vkit presets/velora_gt.vveh renders/velora_gt/hd_ fD 1440 810 --spp 24 --sky road --lights
build/trace_shot valtorre.vkit presets/velora_gt.vveh renders/velora_gt/hd_ r 1440 810 --spp 24 --sky road --turn 0.5 --lights
```

`vgcli` ayrıca aynı mesh'in GLB ve VMesh dosyalarını oluşturur. Bunlar
yeniden üretilebildiği için depoya büyük ikili dosya olarak eklenmedi.
