# Ezilme ve parçalanma

![Aynı modül, farklı çarpmalar: elle çizilen arabalar](qa/ezilme/arabalar.jpg)

Modüldeki her araba (elle çizilen 17 araba, 26 tasarım, rastgele üretilenler) çarpınca ezilir ve parçalanır: sac katlanır, boya çatlar ve sıyrılır, camlar çatlar ya da dökülür, tampon, kaput, çamurluk, kapı, far, ayna ve teker bağlantıları zorlanınca sallanır ya da kopar, lastik patlar. Kopan tamponun arkasında tampon demiri, radyatör ve far yuvaları vardır. Tarif dosyası değişmedi: `.vveh` yine 126-135 bayt, eski arabalar çarpmadıkça bit bit aynı.

**Stüdyoda denemek için:** sağ panelde **Çarpma denemesi**. Neye çarpacağını ve hızı seç, **Çarp**. **Bir daha çarp** hasarın üstüne ekler, **Onar** arabayı yeniler. Komut satırından resim: `AracStudyosu --vveh araba.vveh --carp yarim:64 --shot resim.png`.

## Oyuna bağlama

Dört parça var, hepsi `core/` içinde, motordan bağımsız C++17, OpenGL ya da Vulkan istemez:

| Dosya | İşi |
|---|---|
| `vk_crush` | arabanın taşıyıcı iskeleti ve çarpma hesabı; sonuç sağlam arabadan ezik arabaya giden tek bir harita |
| `vk_crash` | bağlantılar, camlar, lamba, lastik, motor; hangi parça ne zaman kopar |
| `vk_inner` | kopan parçanın arkasında görünen demir, radyatör, far yuvası |
| `vk_wreck` | ezik arabanın çizilecek mesh'i, istenen LOD için |
| `vk_damage_glsl.h` | gölgelendiriciye eklenecek satırlar: hasarlı boya, inik lastik, ilk kaba bükme |

### 1. Yüklerken, araba tarifi başına bir kez

```cpp
#include "vk_crash.h"
vg::GenOptions g; g.runtimeBody = true; g.lod = 1;            // LOD1 yeter, bütün LOD'lara hizmet eder
auto model = vg::CrashModel::build(vg::assemble(*kit, spec, g));   // ~0,3 sn, yükleme iş parçacığında
vg::CrashCar hasar(model);                                    // yoldaki her araba için bir tane, 0,2-0,4 MB
```

### 2. Fizik sert bir temas bildirince

```cpp
vg::Impact i;                                  // hepsi arabanın kendi eksenlerinde: +X sol, +Y yukarı, +Z ileri, metre
i.velocity[2] = 14;                            // ilk temas anındaki hız, m/sn
vg::Obstacle o; o.kind = vg::OB_WALL;          // OB_WALL, OB_BOX, OB_POLE (ağaç, direk) ya da OB_HULL (herhangi bir dışbükey cisim)
o.pos[2] = 2.4f; o.axis[2][2] = -1;            // duvarın bir noktası ve arabaya bakan yönü
i.obstacles.push_back(o);
auto olaylar = hasar.hit(i);                   // 50-300 ms, iş parçacığında; aynı araba aynı anda tek iş parçacığında
```

İki araba birbirine çarpınca ikisinin de çarpmasını `carsMeet` kurar. Her araba ötekini, o ana kadarki ezik hâliyle, katı bloklar olarak görür ve darbenin yarısını alır:

```cpp
vg::Impact ia, ib; vg::carsMeet(a, pozA, hizA, donmeA, b, pozB, hizB, donmeB, ia, ib);   // poz: dönüş satırları + konum, dünya eksenleri
a.hit(ia); b.hit(ib);                          // iki ayrı iş parçacığında çalışabilir
```

Hafif sürtünmeleri (temas hızı kabaca 2 m/sn altı) göndermeye değmez, iz bırakmaz.

### 3. Ekrana üç adımda getir

Tam mesh yarım saniyeden uzun sürebilir; araba o süre sağlam görünmemeli.

| Adım | Ne zaman | Nasıl |
|---|---|---|
| Kaba bükme | `hit()` biter bitmez, bir sonraki karede | `CrushField(hasar.crush).texture(...)` ile 3B doku (RGBA16F, 0,2 MB) yükle; elindeki sağlam mesh'i köşe gölgelendiricisinde `vgBend()` ile bük. Tam hesaptan ortalama 1-1,5 mm sapar |
| Kaba mesh | +50-200 ms | `wreckMesh(hasar, lodMesh, lod, {false, false})`: kopan parçalar, camlar, iç aksam; katlar yok |
| Tam mesh | +0,1-1,3 sn | `wreckMesh(hasar, lodMesh, lod)`: ince katlar, sıklaştırılmış sac, boya hasarı |

Yakındaki arabaya LOD0 ya da LOD1, uzaktakine LOD2-3 hesaplat. `CrashMesh::car` çizilecek araba, `paint` köşe başına hasar boyası, `wheelPose` ve `car.wheels` eğilmiş tekerler, `flat` inik lastiğin ne kadar çöktüğü. `standing()` arabanın kalan lastiklerinin üstünde nasıl durduğunu verir.

### 4. Olayları oynat

| Olay | Oyunda karşılığı |
|---|---|
| `PieceLoose` | parça sallanıyor; mesh'te yerinden oynamış durur, istersen ona gevşek bir eklem ver |
| `PieceOff` | `CrashMesh::off` içindeki aynı `piece` artık ayrı bir katı cisim: `hulls`, `mass`, `center` hazır, olaydaki `velocity` ve `spin` ile fırlat. Yalnız yeni olaylar için cisim yarat; `off` önceki çarpmalarda kopanları da taşır |
| `GlassCracked`, `GlassBroken` | ses ve cam tozu parçacıkları, `pos` noktasında |
| `LampOut` | o lambanın ışık kaynağını kapat |
| `TyreBurst`, `RadiatorHoled`, `EngineDead` | patlama sesi, buhar, duran motor |

Oyunun fiziği bir parçayı kendisi koparırsa (sallanan tampon yola takıldı) `hasar.detach(parca)` çağır ve mesh'i yenile.

### 5. Hasar ayarı

- **Yok:** `hit()` çağrılmaz.
- **Görünür:** 2-4. adımlar; `drive` okunmaz.
- **Gerçekçi:** ayrıca `hasar.drive`: motor gücü (`power`), soğutma (`cooling` 0 ise motor bir dakikada ısınır), düz gitmek için gereken direksiyon (`pull`), ek yuvarlanma direnci (`drag`), teker başına kayma, toe, kamber, patlak, kopuk, dört köşenin lambası.

Kayıt, tekrar ve çevrim içi oyunda mesh taşınmaz: çarpmaların listesini (`Impact`) sakla, karşı tarafta aynı sırayla `hit()` çağır. Aynı exe ile sonuç bit bit aynıdır; farklı derleyicilerle küçük farklar çıkabilir. Yavaş çekim için `Impact::snapshots` ara hâlleri de saklar.

### 6. Gölgelendirici

`vg::damageVertexGLSL()` ve `vg::damageFragmentGLSL()` metin döndürür; GLSL 330 ve üstünde, Vulkan GLSL dahil, olduğu gibi çalışır, uniform istemez. Kendi gölgelendiricinin başına ekle ya da satırları kopyala:

```glsl
layout(location = 5) in vec4 hasar;                   // DamagePaint, UNORM8 x 4; sağlam arabada 0
...
if (dot(hasar, vec4(1)) > 0.004)
    vgWear(hasar, yerelKonum, yerelNormal, boyaliSacMi, renk, metallik, puruz, vernik, vernikPuruz, pul);
```

Bu satırlar olmadan araba yine ezilir, yalnız boya yeni gibi kalır. Stüdyo aynı metni kullanır.

## Bedeli

Dört çekirdekli bulut makinesinde, Albanella (LOD0 1,45 milyon, LOD1 597 bin üçgen):

| | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| kaba mesh | 209 ms | 105 ms | 53 ms | 38 ms |
| tam mesh | 1039 ms | 572 ms | 130 ms | 55 ms |
| duvara 50 km/s sonrası üçgen, araba | 1,48 M | 619 bin | 223 bin | 114 bin |

- **Hazırlık:** araba tarifi başına 0,3-0,4 sn ve 2-3,5 MB. **Yoldaki her araba:** 0,2-0,4 MB; kopan parçası varsa 0,5-0,9 MB daha.
- **Çarpma hesabı:** tek çekirdekte 30-300 ms. Uzun süren sürtünmeler üst sınıra yaklaşır.
- **Ezik LOD1 mesh:** 12-21 MB. Sağlam arabanın üçgenleri örneklenerek (instance) çiziliyorsa ezik araba kendi kopyasını ister.
- Kopan parçaların üçgenleri ayrıca sayılır: LOD1'de önden sert çarpmada 100-200 bin.

## Ne kadar gerçek

| Çarpma | Hız | En derin ezik, 44 araba | Ortadaki araba |
|---|---|---|---|
| Duvar, tam önden | 50 km/s | 0,40-0,87 m | 0,63 m |
| Duvar, genişliğin %40'ı | 64 km/s | 0,72-1,27 m | 0,92 m |
| Direk, önden | 40 km/s | 0,42-0,76 m | 0,65 m |
| Direk, yandan | 32 km/s | 0,22-0,83 m | 0,44 m |
| Araba, yandan | 50 km/s | 0,12-0,42 m | 0,20 m |
| Duvar, arkadan | 40 km/s | 0,34-1,00 m | 0,48 m |
| Tavan üstü | 15 km/s | 0,11-0,49 m | 0,22 m |
| İki araba kafa kafaya | 40 + 40 km/s | 0,33-0,65 m | 0,49 m |

Ölçülen 44 araba: elle çizilen 17 araba, 11 tasarım, 16 rastgele araba. Hızlar gerçek çarpma testlerinin hızları ya da onlara yakın; ezik derinlikleri genel bilgiye göre ayarlandı, tek tek test raporlarından doğrulanmadı. Hiçbir araba getirdiğinden fazla enerji yutmaz, uzak uç bir milimetre bile kıpırdamaz.

## Sınama

`crushtest valtorre.vkit araba.vveh...` her arabayı yedi çarpmadan geçirir, sonra aynı arabayla kafa kafaya ve yandan çarpıştırır. Baktıkları: aynı çarpma bit bit aynı sonuç, geçersiz sayı yok, yutulan enerji getirilenden fazla değil, ezik beklenen aralıkta, uzak uç yerinde, sac dikişleri açılmamış, kopan parçanın gövdesi ve kütlesi var, çarpmamış araba birebir aynı, ikinci çarpma birikiyor, onarınca yeni araba. 44 arabanın hepsi temiz (elle çizilen 17, 11 tasarım, 16 rastgele: `--random 16 5000`); GitHub'da her push'ta çalışır.

| | |
|---|---|
| ![Albanella, genişliğin %40'ı duvara, 64 km/s](qa/ezilme/on.jpg) | ![Muflone, direğe yandan 32 km/s](qa/ezilme/yan.jpg) |
| ![Damigella, arkadan 50 km/s](qa/ezilme/arka.jpg) | ![Stüdyodaki Çarpma denemesi](qa/ezilme/studyo.jpg) |

![Rastgele üretilen 16 araba, dört ayrı çarpma](qa/ezilme/rastgele.jpg)

## Zayıf kalan ve denenmeyen yerler

- **Oyunda ve gerçek bir ekran kartında denenmedi.** Süreler bulut makinesinden, resimler yazılımsal OpenGL'den. Vulkan örneği ezilmeyi henüz çizmiyor.
- **BeamNG gibi sürekli yumuşak gövde değil.** Çarpma bir seferde hesaplanır, sonra araba yine katı bir cisim olarak sürülür. Araba bir şeyin üstünde sürünürken ezilmeye devam etmez; oyun her sert temas için yeni bir `hit()` göndermeli.
- **Çarpışma gövdesi güncellenmez.** Ezik arabanın fizik gövdesini küçültmek istersen gövde noktalarını `CrushField::at` ile taşı ve `convexHull` ile yeniden kur.
- **Yandan araba çarpması biraz sert:** gerçek kapılar bu hızda daha çok içeri girebilir.
- **Sac yırtılmaz.** Parçalar bağlantılarından kopar, tek parça sac ortadan ikiye ayrılmaz; çok yüksek hızda araba bölünmez.
- **İki arabada her biri ötekini katı sayar,** bu yüzden ezik biçimler birbirine santim santim oturmaz.
- **İçerisi** bükülür ama hava yastığı, sürücü ve kırılan torpido yok.
- Kopan parçaların stüdyodaki düşüşü yalnız gösterim içindir (düz zemin, sürtünme); oyunun kendi fiziği kullanılmalı.
