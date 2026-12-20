# Valtorre Araç Stüdyosu

Vulkan / C++ oyunları için araç tasarım platformu. Kullanıcı birkaç tıkla araç tasarlar; oyuna giden dosya **yaklaşık 100 bayt** olur. Oyun, editördeki çekirdeğin aynısıyla aracı yükleme anında üretir; her LOD aynı dosyadan çıkar.

![Editör](docs/img/editor_basla.png)

![Kapılar, kaput ve bagaj açık](docs/img/kapilar_acik.png)

## Hemen aç (Windows, tek tık)

1. GitHub'da **Code → Download ZIP** ile indir ve bir klasöre aç.
2. **`AracStudyosu.exe`** dosyasına çift tıkla. Kurulum yok, DLL yok, internet gerekmez.
3. İmzasız bir exe olduğu için Windows "bilgisayarınız korundu" diyebilir: **Ek bilgi → Yine de çalıştır**.

Gereken tek şey OpenGL 3.3 destekleyen bir ekran kartı (son 12 yılın her kartı). Kaydedilen araçlar exe'nin yanındaki `araclar/` klasörüne gider; Türkçe karakterli klasör yollarında da çalışır.

## Editör nasıl kullanılır

| Sekme | Ne yapar |
|---|---|
| **Başla** | 9 hazır Valtorre modeli (Sferza, Gemma, Ondina, Lucerna, Solenne, Sovrana, Rocca, Corteo, Strale), tek tıkla gövde tipi (Sedan, Hatchback, Coupé, SUV, Minivan, Süper otomobil), rastgele araç |
| **Şekil** | "Hızlı şekil" düğmeleri: her tık birkaç ayarı birlikte değiştirir (Sportiflik, Boyut, Lüks, Arazi, Agresif yüz, Kabin konumu). Altında ölçü ve siluet sürgüleri |
| **Detay** | Far tipi, ızgara deseni, hava girişleri, ön dudak, stop tipi, egzoz, difüzör, rüzgarlık, ayna, kapı kolu, menfezler, krom, plastik kaplama |
| **Tekerlek** | 7 jant tasarımı, 15–23", kol sayısı, jant rengi, lastik ölçüsü, kaliper rengi, fren diski |
| **Renk** | İtalyan paleti + özel renk, boya tipi (düz, metalik, inci, mat, saten), iki renk, süs rengi, cam koyuluğu, döşeme |
| **Tümü** | 71 parametrenin hepsi |

Alt çubuk: Stüdyo / Toscana / Gece ışığı, farlar, fren lambası, kapı-kaput-bagaj açma, döndürme, kamera açıları, 1920×1080 fotoğraf. Fare: sol tuş döndür, sağ tuş yükseklik, tekerlek yakınlaştır, çift tık sıfırla. `Ctrl+Z` / `Ctrl+Y` geri al / yinele, `Ctrl+S` kaydet.

## Neden bu kadar küçük

Araç bir mesh olarak değil, **tarif** olarak saklanır: 71 parametre, her biri tek bayt. Oyun aynı `vehgen` çekirdeğiyle mesh'i üretir. Editör de değerleri aynı bayt adımlarına yuvarladığı için gördüğün araç oyundakiyle bire bir aynıdır.

Ölçümler (Lucerna, bu depodaki sürüm, 4 çekirdekli 2,3 GHz Xeon, tek iş parçacığı):

| | Boyut | Not |
|---|---|---|
| `.vveh` tarif | **96 bayt** | oyuna giden dosya; LOD0–LOD3 hepsi bundan |
| `.vmesh` pişmiş mesh (LOD0) | 981 KB | çekirdeği kullanmak istemeyen motorlar için, kuantize + sıkıştırılmış |
| `.glb` (LOD0) | 9,8 MB | Blender'da incelemek için |

| LOD | Üçgen (tekerlekler dahil) | Üretim süresi |
|---|---|---|
| 0 | ~481 bin | 150–250 ms |
| 1 | ~252 bin | 70–100 ms |
| 2 | ~107 bin | 27–42 ms |
| 3 | ~59 bin | 13–20 ms |

Süreler tek çekirdekte; oyunda aracı arka plan iş parçacığında üretip önbelleğe almak yeterli.

550 araçlık bir garaj tarif olarak yaklaşık **53 KB** tutar.

## Oyuna entegrasyon (Vulkan / C++)

`core/` klasöründeki 5 `.cpp` ve 5 başlık dosyasını projene ekle (C++17, bağımlılık yok) ya da CMake ile `vehgen` kütüphanesini bağla.

```cpp
#include "vehgen.h"

vg::Spec spec;
vg::loadSpecFile("araclar/Valtorre Lucerna.vveh", spec);   // ~100 bayt

vg::GenOptions opt;
opt.lod = 0;                         // 0 en detaylı ... 3 en hafif
vg::VehicleMesh car = vg::generate(spec, opt);   // iş parçacığında çalıştırıp önbelleğe al

// Kolay yol: tek vertex/index tamponu, malzemeye göre alt parçalar
vg::Part all = vg::flatten(car);
//   all.verts   -> vg::Vertex { float pos[3], nrm[3], uv[2]; }  (32 bayt, VkBuffer'a doğrudan)
//   all.indices -> uint32
//   all.submeshes[i] = { material, firstIndex, indexCount }  -> vkCmdDrawIndexed
//   car.materials[material] -> PBR değerleri (renk, metallic, roughness, clearcoat, flake, opaklık, ışık türü)
```

Hareketli parçalar için `flatten` yerine `car.parts` kullan: `body`, `door_front_R/L`, `door_rear_R/L`, `hood`, `trunk`... Her parçanın `pivot`, `axis` ve `openAngle` değeri var (menteşe). Tekerlekler tek bir şablon (`car.wheel`: dönen kısım + kaliper) ve 4 konum (`car.wheels[4]`, sol taraf X'te aynalanır).

Işıklar malzeme bayraklarıyla gelir: `MF_LIGHT_HEAD`, `MF_LIGHT_DRL`, `MF_LIGHT_TAIL`, `MF_LIGHT_BRAKE`, `MF_LIGHT_INDICATOR`. Motor bu bayraklara göre emisyonu açıp kapatır.

Koordinatlar glTF ile aynı: metre, +Y yukarı, araç +Z'ye bakar, sağ taraf −X, üçgenler önden saat yönünün tersine.

**Çalışan örnek:** `sample/vulkan_sample.cpp` bir `.vveh` dosyasını okur, mesh'i üretir, Vulkan ile ekran dışında çizer ve PNG yazar (pencere gerekmez).

```
cmake -B build -DVG_BUILD_VULKAN_SAMPLE=ON
cmake --build build --config Release
build/vulkan_sample presets/solenne.vveh solenne.png 1
```

![Vulkan örneği](docs/img/vulkan_sample.png)

Çekirdeği kullanmak istemezsen editördeki **Pişmiş mesh** düğmesi `.vmesh` yazar; okuyucu `vg::loadVMesh()`.

## Dosya formatları

**`.vveh`** (küçük uç): `"VVEH"`, sürüm (1 bayt), parametre sayısı (1 bayt), her parametre 1 bayt, isim uzunluğu + isim (UTF-8), CRC-16. Yeni parametreler sona eklenir; eski dosyalar yeni sürümde varsayılan değerlerle açılır.

**`.vmesh`**: `"VMSH"` + sıkıştırılmış akış: malzemeler, parçalar (16 bit konum, oktahedral normal, half UV, delta kodlu indeks), tekerlek şablonu ve konumları.

## Derleme

```
# Windows (Visual Studio 2022 veya MinGW) / Linux
cmake -B build
cmake --build build --config Release
# Linux'tan Windows exe'si
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw.cmake && cmake --build build-win
```

Kökteki `AracStudyosu.exe`, MinGW ile statik derlenmiş sürümdür (yalnızca Windows'un kendi DLL'lerini kullanır). `.github/workflows/build.yml` her push'ta Windows (MSVC) ve Linux derlemesini kontrol eder.

## Şu anki durum (dürüst)

Hazır olanlar:
- Gerçek açılan kapılar, kaput, bagaj (menteşe ekseniyle), gerçek panel boşlukları, çift katmanlı kapı, motor bölmesi.
- Kesilmiş cam açıklıkları ve çerçeveleri, ışık cepleri, projektör mercekleri, LED çerçeve, ızgara desenleri (petek, çıta, ağ, elmas), menfezler, plakalar, yakıt kapağı.
- Delikli fren diski, kaliper, desenli lastik, 7 jant tasarımı; iç mekânda koltuk, torpido, direksiyon, konsol.
- Clear-coat'lu PBR boya, metalik pul, iki renk, çamurluk kaplamaları; 4 LOD.

Henüz AAA seviyesinde olmayanlar:
- Gövde formu parametrik kesitlerden çıktığı için yüzey dili sade; gerçek bir otomobil tasarımcısının elle verdiği keskin karakter çizgileri, iç bükey yüzeyler ve karmaşık tampon formları yok.
- İç mekân ve motor bölmesi basit bloklardan oluşuyor.
- Doku (texture) yok; kir, hasar, çıkartma ve logo yok.
- Önizleme ekranında ekran-uzayı gölge (AO) ve gerçek zamanlı yansıma yok; asıl görüntü kalitesi senin motorunun ışıklandırmasına bağlı.
- Windows exe'si GitHub CI'da yazılımsal OpenGL (Mesa) ile, adı Türkçe karakterli bir klasörde açıldı; ekran görüntüsü, kaydetme, pişmiş mesh, glb ve fotoğraf testinden geçti. Gerçek bir ekran kartında bizzat denenmedi.

## Lisanslar

Üçüncü parti: Dear ImGui (MIT), GLFW (zlib), stb_image_write (MIT / kamu malı), Barlow yazı tipi (SIL OFL 1.1), Khronos başlıkları (MIT). Lisans metinleri `third_party/` altında.
