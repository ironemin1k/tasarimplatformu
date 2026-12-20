# Valtorre Araç Stüdyosu

Vulkan / C++ oyunları için araç tasarım platformu. Kullanıcı birkaç tıkla araç tasarlar; oyuna giden araç dosyası **yaklaşık 44 bayt** olur. Oyun aracı yükleme anında, oyunla bir kez gelen ortak parça kütüphanesinden (`valtorre.vkit`, 20,7 MB) kurar.

![Editör](docs/img/editor_govde.png)

![Oranlar: aynı Strale kısa, fabrika ve uzun](docs/img/oranlar.png)

![Yakın plan: far, ayna, ön cam, çamurluk (Solenne)](docs/img/yakin_plan.png)

## Hemen aç (Windows, tek tık)

1. GitHub'da **Code → Download ZIP** ile indir ve bir klasöre aç.
2. **`AracStudyosu.exe`** dosyasına çift tıkla. `valtorre.vkit` aynı klasörde durmalı. Kurulum yok, DLL yok, internet gerekmez.
3. İmzasız bir exe olduğu için Windows "bilgisayarınız korundu" diyebilir: **Ek bilgi → Yine de çalıştır**.

Gereken tek şey OpenGL 3.3 destekleyen bir ekran kartı. Kaydedilen araçlar exe'nin yanındaki `araclar/` klasörüne gider; Türkçe karakterli klasör yollarında da çalışır.

## Sürüm 2: neden temel değişti

İlk sürüm her parçayı (gövde, cam, far, ayna, iç mekân) ayrı bir formülden, birbirinden habersiz üretiyordu. Ölçünce her arabada 14–23 bin üçgen çiftinin birbirinin içinden geçtiği çıktı; örneğin iç mekân arka jantların, cam çıtaları kaportanın içindeydi. 96 baytlık saf formülle hem temiz birleşen hem de AAA görünen bir gövde çıkmıyordu.

Sürüm 2'de araçlar formülle üretilmiyor:

- **Parçalar Blender modellerinden:** 9 Valtorre modeli bir kütüphaneye çevrildi. Gövde kabuğu, cam ve çıtaları, far/stop üniteleri, kapılar, kaput, bagaj, kokpit, alt takım, lastik ve fren ayrı parçalar; araba başına 550–780 bin üçgen.
- **Oranlar tek bir bükmeyle değişir:** ön/arka çıkıntı, dingil mesafesi, genişlik, tavan yüksekliği ve yerden yükseklik bütün araca aynı anda uygulanan, her eksende sürekli artan (tersinir) bir bükmeyle değişir. Böyle bir bükme, birbirine değmeyen iki yüzeyi birbirine değdiremez. Tekerleklerin çevresinde bükmenin eğimi 1 olduğu için teker yuvaları tam yuvarlak kalır.
- **Jantlar kütüphaneden:** 9 aracın jantı ve 3 mod jant her gövdeye takılabilir; jant o aracın lastiğine ve frenine göre ölçeklenir, kaliperin içine girecekse kol yüzü dışa çekilir.
- **Renkler:** boya (5 tip), jant, kaliper, krom süsler, cam koyuluğu, döşeme.

## İç içe geçme ölçümü

`tools/isect_kit.cpp` her gövdeyi fabrika hâlinde, bütün oran ayarları en uçtayken (max ve min) ve 12 jantın her biriyle kurar, üçgen üçgen kesişmeleri sayar. Sonuçlar ve yöntem: [docs/olcum.md](docs/olcum.md).

Kısaca:
- Oran ayarlarını en uca çekmek 4 gövdede hiçbir yeni parça çiftini değdirmiyor; 5 gövdede fabrika hâlinde zaten çok yakın duran tek bir çift (ör. Lucerna'da stop kromu ile stop camı) sürgü en uçtayken değmeye başlıyor.
- Lastik ile gövde arasında dışarıdan görünen kesişme: 9 gövdede, uç ayarlarda da 0.
- Jant ile kaliper: 9 gövde × 12 jant = 108 kombinasyonun hepsinde 0.
- Yerden yükseklik aralığı her gövde için kütüphane kurulurken lastiğe karşı 5 mm adımlarla denenip saklanıyor.

## Ön cam ve sütun birleşimleri

Sütun, ön cam ve kapı üstü birleşimlerinde görülen tırtıkların iki nedeni vardı, ikisi de düzeltildi:

- **Yüzey normalleri:** Blender modellerinde kalın camların ve kıvrık panel kenarlarının kenar köşeleri, yüzle kenardaki ince duvar arasında paylaşılıyordu. Bu köşelerin normali 30–50 derece duvara doğru eğikti; yansımalar büyük üçgenleri diş diş gösteriyordu. `tools/kitbuild.cpp` artık normalleri yüzlerden yeniden hesaplıyor (camda 30, diğer malzemelerde 45 derecelik kırılma açısıyla); açının üstünde ayrılan köşe ayrı tepe noktası alıyor. Şekil değişmiyor, yalnızca gölgelendirme.
- **Önizlemede cam sırası:** Üst üste binen camlar (sütun camının altındaki kapı camı, kalın camın iki yüzü) üçgen sırasıyla karıştırılıyordu; sonuç üçgenden üçgene değişiyordu. Editör ve Vulkan örneği artık önce camın derinliğini yazıp yalnızca en öndeki cam katmanını boyuyor. Kendi motorunda camı sıralı çizmiyorsan aynısını yapmanı öneririm.

`tools/normcheck.cpp` her gövdeyi fabrika hâlinde ve bütün oranlar en uçtayken, 4 LOD'da kurar ve boya, cam ve süslerde normali kendi üçgeninden 25 dereceden fazla sapan köşeleri sayar. LOD0'da bu oran %4,6–9,2'den %0,05–0,5'e indi; tablo [docs/olcum.md](docs/olcum.md) içinde.

![Sütun ve kapı üstü birleşimi: önce ve şimdi](docs/img/sutun_once_sonra.png)

![Aynı birleşim bütün oranlar en büyük ve en küçükken](docs/img/sutun_uc_ayarlar.png)

## Editör

| Sekme | Ne yapar |
|---|---|
| **Gövde** | 9 Valtorre: Sferza, Gemma, Ondina, Lucerna, Solenne, Sovrana, Rocca, Corteo, Strale; rastgele araç |
| **Oranlar** | "Hızlı oran" düğmeleri (Sportiflik, Boy, Arazi duruşu, Kabin) ve ön çıkıntı, dingil, arka çıkıntı, genişlik, tavan, yerden yükseklik sürgüleri |
| **Tekerlek** | 12 jant (görselli), jant çapı (lastik dış çapı aynı kalır), dışa açıklık, jant ve kaliper rengi |
| **Renk** | İtalyan paleti + özel renk, boya tipi, krom süsler, cam koyuluğu, döşeme |
| **Tümü** | Bütün ayarlar |

Alt çubuk: Stüdyo / Toscana / Gece ışığı, farlar, fren lambası, kapı-kaput-bagaj açma, döndürme, kamera açıları, 1920×1080 fotoğraf. Fare: sol tuş döndür, sağ tuş yükseklik, tekerlek yakınlaştır, çift tık sıfırla. `Ctrl+Z` / `Ctrl+Y` geri al / yinele, `Ctrl+S` kaydet.

## Boyutlar ve süreler

4 çekirdekli 2,3 GHz Xeon, tek iş parçacığı, bu depodaki sürüm:

| | Boyut |
|---|---|
| `.vveh` araç tarifi | **42–44 bayt** |
| `valtorre.vkit` ortak kütüphane | **20,7 MB** (9 gövde + 12 jant, her biri 4 LOD; oyunla bir kez gelir) |
| `.vmesh` pişmiş araç (Lucerna, LOD0) | 2,3 MB (kütüphaneyi kullanmak istemeyen motorlar için) |
| `.glb` (Lucerna, LOD0) | 17 MB (Blender'da incelemek için) |

| Gövde | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| Sferza | 782 bin, 37 ms | 335 bin, 26 ms | 148 bin, 12 ms | 82 bin, 8 ms |
| Gemma | 550 bin, 21 ms | 207 bin, 9 ms | 111 bin, 8 ms | 54 bin, 5 ms |
| Lucerna | 612 bin, 25 ms | 236 bin, 15 ms | 114 bin, 9 ms | 56 bin, 4 ms |
| Solenne | 696 bin, 25 ms | 277 bin, 14 ms | 121 bin, 10 ms | 58 bin, 7 ms |
| Strale | 556 bin, 18 ms | 203 bin, 10 ms | 113 bin, 6 ms | 58 bin, 5 ms |

Süre, kütüphane belleğe açıldıktan sonra aracın kurulması (çözme + bükme + boyama). Kütüphanenin açılması bir kez, ~50 ms. LOD2'den itibaren iç mekân, LOD3'te alt takım düşer.

550 araçlık bir garaj tarif olarak yaklaşık 24 KB tutar.

## Oyuna entegrasyon (Vulkan / C++)

`core/` klasöründeki 3 `.cpp` ve 2 başlık dosyasını, `third_party/meshoptimizer/` altındaki `vertexcodec.cpp` ve `indexcodec.cpp` ile birlikte projene ekle (C++17) ya da CMake ile `vehgen` kütüphanesini bağla.

```cpp
#include "vehgen.h"

// oyun açılırken bir kez
std::shared_ptr<vg::Kit> kit = vg::loadKitFile("valtorre.vkit");

vg::Spec spec;
vg::loadSpecFile("araclar/Valtorre Lucerna.vveh", spec);   // ~44 bayt

vg::GenOptions opt;
opt.lod = 0;                                   // 0 en detaylı ... 3 en hafif
vg::VehicleMesh car = vg::assemble(*kit, spec, opt);   // birkaç ms; iş parçacığında çalıştırılabilir

// Kolay yol: tek vertex/index tamponu, malzemeye göre alt parçalar
vg::Part all = vg::flatten(car);
//   all.verts   -> vg::Vertex { float pos[3], nrm[3], uv[2]; }  (32 bayt, VkBuffer'a doğrudan)
//   all.indices -> uint32
//   all.submeshes[i] = { material, firstIndex, indexCount }  -> vkCmdDrawIndexed
//   car.materials[material] -> PBR değerleri (renk, metallic, roughness, clearcoat, opaklık, ışık türü)
```

Hareketli parçalar için `flatten` yerine `car.parts` kullan: `Body`, `Door_F_L`, `Door_F_R`, `Door_R_L`, `Door_R_R`, `Hood`, `Trunk_Lid` / `Tailgate` / `Engine_Cover`, `Interior`, `Underbody`. Kapı, kaput ve bagajın `pivot`, `axis` ve `openAngle` değeri var. Tekerlekler ön (`car.wheel`) ve arka (`car.wheelRear`) şablon olarak gelir (dönen kısım + kaliper), 4 konumu `car.wheels[4]`, sol taraf X'te aynalanır.

`car.sockets` egzoz uçları, far ışık kaynakları, ağırlık merkezi, kokpit kamerası ve çeki noktalarını verir (`SKT_Exhaust_0_L_Out`, `SKT_Light_Headlamp_L`, `SKT_COM`...).

Işıklar malzeme bayraklarıyla gelir: `MF_LIGHT_HEAD`, `MF_LIGHT_DRL`, `MF_LIGHT_TAIL`, `MF_LIGHT_BRAKE`, `MF_LIGHT_INDICATOR`, `MF_LIGHT_REVERSE`; ekranlar `MF_SCREEN`.

Koordinatlar: metre, +Y yukarı, araç +Z'ye bakar, sol taraf +X, üçgenler önden saat yönünün tersine. Parçalar çift yüzlü çizilmeli (cull kapalı).

**Çalışan örnek:** `sample/vulkan_sample.cpp` kütüphaneyi ve bir `.vveh` dosyasını okur, aracı kurar, Vulkan ile ekran dışında çizer ve PNG yazar.

```
cmake -B build -DVG_BUILD_VULKAN_SAMPLE=ON
cmake --build build --config Release
build/vulkan_sample valtorre.vkit presets/solenne.vveh solenne.png 1
```

![Vulkan örneği](docs/img/vulkan_sample.png)

## Dosya formatları

**`.vveh`** (sürüm 2): `"VVEH"`, sürüm, parametre sayısı, her parametre 1 bayt (gövde, 6 oran, jant, jant çapı, dışa açıklık, boya RGB, boya tipi, jant rengi, kaliper, krom süs, cam, döşeme), isim uzunluğu + isim (UTF-8), CRC-16. İlk sürümün (formülle üretilen) dosyaları bu sürümde açılmaz.

**`.vkit`**: gövde ve jant blokları; her parça 16 bit konum + 16 bit oktahedral normal olarak kuantize, meshoptimizer'ın vertex/index kodlayıcısıyla sıkıştırılmış, 4 LOD. Ayrıntı: `core/vk_format.h`.

**`.vmesh`**: tek araç, kuantize ve sıkıştırılmış hazır mesh; okuyucu `vg::loadVMesh()`.

## Kütüphaneyi yeniden kurmak

`tools/kitbuild.cpp` Blender'dan çıkan glTF araçları okur, parçalara ayırır, LOD'ları meshoptimizer ile üretir ve `valtorre.vkit` yazar. Kaynak `.blend` / `.glb` dosyaları bu depoda değil (araba başına 15–23 MB). Yeni bir gövde eklemek için aynı isimlendirmeyle (Body_Shell, Pivot_Door_F_L, WFL / WFL_Tyre / WFL_Rim / WFL_Brake, SKT_...) dışa aktarılmış bir glb yeterli.

```
build/kitbuild <araba_tasarim klasörü> valtorre.vkit
build/isect_kit valtorre.vkit [gövde#] [--visible]
build/normcheck valtorre.vkit [gövde#]
```

## Derleme

```
# Windows (Visual Studio 2022 veya MinGW) / Linux
cmake -B build
cmake --build build --config Release
# Linux'tan Windows exe'si
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw.cmake && cmake --build build-win
```

Kökteki `AracStudyosu.exe`, MinGW ile statik derlenmiş sürümdür (yalnızca Windows'un kendi DLL'lerini kullanır). `.github/workflows/build.yml` her push'ta Windows (MSVC) ve Linux derlemesini yapar, exe'yi Türkçe karakterli bir klasörde yazılımsal OpenGL ile açar ve Linux'ta kesişme ve normal ölçümünü çalıştırır.

## Şu anki durum (dürüst)

Hazır olanlar:
- Blender'da kurulmuş 9 gövde; kapılar, kaput ve bagaj menteşe ekseniyle açılıyor.
- Oran değişikliği parçaları birbirine sokmuyor; jant değişimi kaliperle çakışmıyor (ölçüm yukarıda).
- 4 LOD, her biri hazır; kurulum milisaniyeler.

Henüz AAA seviyesinde olmayanlar:
- Gövdeler 9 modelden biri olmak zorunda; iki gövdenin önünü ve arkasını birleştirmek gibi parça karıştırma yok. Oranlar ±%8–15 aralığında; bunun dışına çıkmak modelin karakterini bozar.
- Modellerin kendi içinde, süslerin gövdeye gömüldüğü yerlerde ve kapı iç kaplamasının kapı sacına birleştiği yerlerde tasarım gereği kesişen yüzeyler var (ölçüm sayfasında). Baktığım yakın planlarda temiz birleşim olarak görünüyorlar, ama hepsi tek tek incelenmedi.
- İç mekân sade: koltuklar ve torpido basit formlar. Sferza dışındaki modellerde motor bölmesi yok.
- Doku (texture) yok; Sferza'daki dikiş, ekran ve ızgara ağı dokuları kütüphanede ortalama renge indirgendi. Kir, hasar, çıkartma yok.
- Önizlemede ekran-uzayı gölge (AO) yok; asıl görüntü senin motorunun ışıklandırmasına bağlı.
- Windows exe'si GitHub CI'da yazılımsal OpenGL ile açılıp kaydetme/fotoğraf testinden geçti; gerçek bir ekran kartında bizzat denenmedi.

## Lisanslar

Üçüncü parti: Dear ImGui (MIT), GLFW (zlib), meshoptimizer (MIT), cgltf (MIT), stb_image / stb_image_write (MIT / kamu malı), Barlow yazı tipi (SIL OFL 1.1), Khronos başlıkları (MIT). Lisans metinleri `third_party/` altında.
