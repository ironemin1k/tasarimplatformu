# Ezilme ve parçalanma

![Aynı modül, farklı çarpmalar: elle çizilen arabalar](qa/ezilme/arabalar.jpg)

Modüldeki her araba (elle çizilen 17 araba, 26 tasarım, rastgele üretilenler) çarpınca ezilir ve parçalanır: sac katlanır, boya çatlar ve sıyrılır, camlar çatlar ya da dökülür, lastik patlar. Her parçanın kendi kırılma biçimleri var ve aynı tür çarpma her arabada başka türlü biter: far yalnız çatlayabilir, camı dökülebilir, yuvasına gömülebilir ya da yuvasından çıkıp kablosuyla sallanabilir. Kopan tamponun arkasında tampon demiri, radyatör ve far yuvaları vardır. Tarif dosyası değişmedi: `.vveh` yine 126-135 bayt, eski arabalar çarpmadıkça bit bit aynı.

**Stüdyoda denemek için:** sağ panelde **Çarpma denemesi**. Neye çarpacağını, hızı, açıyı ve yeri seç, **Çarp**. **Bir daha çarp** hasarın üstüne ekler, **Onar** arabayı yeniler, **Sarsıp sallandır** asılı kalan parçaları sallar. **Her çarpma farklı** açıkken onarılan her araba yeni bir numara alır ve başka türlü kırılır; aynı numara, aynı çarpma, aynı hasar. Komut satırından resim: `AracStudyosu --vveh araba.vveh --carp yarim:64 --carpno 7 --shot resim.png` (`yarim:64:20:-0.5` = 20° açıyla, yarım sola kaymış).

![Aynı araba, aynı duvar, aynı hız; altı ayrı kaza](qa/ezilme/ayni_carpma.jpg)

## Parçalar nasıl kırılır

Neyin olacağını önce o parçanın gerçekten ne kadar zorlandığı belirler (ezilme, kopan bağlantı, sarsıntı), kalanını arabanın ve çarpmanın şansı. Hafif zorlanan parça yalnız çatlar, sert zorlanan çoğunlukla kopar; aradaki her basamakta birkaç yol vardır.

| Parça | Nasıl kırılır |
|---|---|
| Far, stop lambası, sis ve gündüz farı | camı çatlar · camı dökülür, içi açıkta kalır · yuvasına gömülür · bir köşesinden yarım çıkar · yuvasından çıkıp kablosuyla sarkar ve sallanır · kopar, yuvada kopuk kablo kalır. Çift lambalı burunlarda her lamba kendi başına kırılır |
| Tampon | çatlar, yırtık açılır · köşesi çamurluktan ayrılır · üst kenarı kopup öne devrilir · bir ucundan yere sarkıp sürünür · ortadan kırılır, bir parçası yola düşer · bütün olarak kopar |
| Izgara | çıtaları kırılıp eksilir · içeri göçer · bir yanından sarkar · düşer |
| Kaput, bagaj kapağı | kırışıp hafif aralanır · açılıp kalır · bir menteşesi kopup çarpılır · uçar |
| Kapı | sıkışıp aralık kalır · savrulup açılır · bir menteşesinden sarkar · kopar |
| Çamurluk | arka ya da ön ucundan gövdeden ayrılıp dışa kıvrılır |
| Ayna | camı çatlar ya da dökülür · boyalı kapağı düşer · katlanır · kablosuyla kapıdan sarkar · kopar |
| Plaka, amblem, marşpiyel, ön dudak, alt koruma, egzoz ucu | bir vidasından ya da ucundan sarkar · kopar |
| Ön ve arka cam | darbe yerinden çatlar, ağın ışın sayısı ve sıklığı değişir · dökülür; yan camlar dağılır |

Bozulan lamba söner; kablosu sağlam kalan, sarkarken bile yanabilir. Farın, camın, tamponun kırıkları yola dökülür. Lambanın oturduğu yerde sac açıksa kopunca kendi yuvası görünür; sacın üstüne oturan lambada yuva o an açılır: kenar contası, vidalar, kablonun çıktığı lastik.

| | |
|---|---|
| ![Farın altı hâli](qa/ezilme/far.jpg) | ![Tamponun altı hâli](qa/ezilme/tampon.jpg) |
| ![Ayna, kapı, kaput](qa/ezilme/diger.jpg) | ![Stop lambaları](qa/ezilme/stop.jpg) |

## Oyuna bağlama

Yedi parça var, hepsi `core/` içinde, motordan bağımsız C++17, OpenGL ya da Vulkan istemez:

| Dosya | İşi |
|---|---|
| `vk_crush` | arabanın taşıyıcı iskeleti ve çarpma hesabı; sonuç sağlam arabadan ezik arabaya giden tek bir harita |
| `vk_crash` | bağlantılar, camlar, lamba, lastik, motor; hangi parça ne zaman kopar |
| `vk_inner` | kopan parçanın arkasında görünen demir, radyatör, far yuvası |
| `vk_fate` | her parçanın nasıl kırıldığı: çatlayan, sarkan, sürünen, bölünen, kopan |
| `vk_wreck`, `vk_break` | ezik arabanın çizilecek mesh'i, istenen LOD için; cam kırıkları, yırtık, kablo, lamba yuvası |
| `vk_sway` | sarkan parçaların salınımı |
| `vk_damage_glsl.h` | gölgelendiriciye eklenecek satırlar: hasarlı boya, inik lastik, ilk kaba bükme |

### 1. Yüklerken, araba tarifi başına bir kez

```cpp
#include "vk_crash.h"
vg::GenOptions g; g.runtimeBody = true; g.lod = 1;            // LOD1 yeter, bütün LOD'lara hizmet eder
auto model = vg::CrashModel::build(vg::assemble(*kit, spec, g));   // ~0,3 sn, yükleme iş parçacığında
vg::CrashCar hasar(model);                                    // yoldaki her araba için bir tane, 0,2-0,4 MB
hasar.seed = arabaninNumarasi;                                // yoldaki her arabaya ayrı bir sayı: şansı bu
```

**Tekrar etmeyen çarpma ile aynı kalan tekrar bir arada:** sonuç iki şeyden çıkar, arabanın `seed` sayısı ve çarpmanın kendi sayıları (hız, açı, yer). Yolda iki çarpma hiçbir zaman birebir aynı olmadığı için iki kaza da aynı olmaz; ama aynı `seed` ve aynı `Impact` her zaman bit bit aynı hasarı verir. Kayıt, tekrar izleme ve çevrim içi oyun için `seed` değerini de sakla. Hiç vermezsen her arabanın şansı 1 olur; çarpmalar yine birbirinden farklı çıkar, yalnız birebir aynı iki çarpma aynı biter.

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

Tam mesh bir saniyeden uzun sürebilir; araba o süre sağlam görünmemeli.

| Adım | Ne zaman | Nasıl |
|---|---|---|
| Kaba bükme | `hit()` biter bitmez, bir sonraki karede | `CrushField(hasar.crush).texture(...)` ile 3B doku (RGBA16F, 0,2 MB) yükle; elindeki sağlam mesh'i köşe gölgelendiricisinde `vgBend()` ile bük. Tam hesaptan ortalama 1-1,5 mm sapar |
| Kaba mesh | +30-460 ms | `wreckMesh(hasar, lodMesh, lod, {false, false})`: kopan parçalar, camlar, iç aksam; katlar yok |
| Tam mesh | +0,1-1,7 sn | `wreckMesh(hasar, lodMesh, lod)`: ince katlar, sıklaştırılmış sac, boya hasarı |

Yakındaki arabaya LOD0 ya da LOD1, uzaktakine LOD2-3 hesaplat. `CrashMesh::car` çizilecek araba, `paint` köşe başına hasar boyası, `wheelPose` ve `car.wheels` eğilmiş tekerler, `flat` inik lastiğin ne kadar çöktüğü. `standing()` arabanın kalan lastiklerinin üstünde nasıl durduğunu verir.

### 4. Olayları oynat

| Olay | Oyunda karşılığı |
|---|---|
| `PieceLoose` | parça gevşedi: mesh'te kırıldığı biçimde durur, sallanmasını 5. adım yapar. Nasıl kırıldığı `hasar.pieces[piece].harm` |
| `PieceSplit` | parçanın bir bölümü koptu (kırılan tampon, düşen ayna kapağı): `CrashMesh::off` içinde aynı `piece` ve `fragment` ile ayrı cisim; kalanı arabada durur |
| `LensCracked` | far, stop ya da ayna camı çatladı: cam sesi, kıvılcım gibi birkaç kırık |
| `PieceOff` | `CrashMesh::off` içindeki aynı `piece` artık ayrı bir katı cisim: `hulls`, `mass`, `center` hazır, olaydaki `velocity` ve `spin` ile fırlat. Yalnız yeni olaylar için cisim yarat; `off` önceki çarpmalarda kopanları da taşır |
| `GlassCracked`, `GlassBroken` | ses ve cam tozu parçacıkları, `pos` noktasında |
| `LampOut` | o lambanın ışık kaynağını kapat; mesh'te lambanın kendisi zaten söner (malzemesi `..._Off` olur). Kablosu sağlam kalan far sallanırken yanmaya devam edebilir, o zaman bu olay gelmez |
| `TyreBurst`, `RadiatorHoled`, `EngineDead` | patlama sesi, buhar, duran motor |

Oyunun fiziği bir parçayı kendisi koparırsa (sürünen tamponun üstünden geçildi) `hasar.detach(parca)` çağır ve mesh'i yenile.

### 5. Sarkan parçaları salla, kırıkları dök

```cpp
vg::Sway salinim; salinim.start(mesh);                        // tam mesh gelince bir kez
// her karede, ivme ve dönüş arabanın kendi eksenlerinde:
salinim.step(dt, ivme, donusHizi);                            // salinim.pose[i], mesh.hanging[i] için 3x4 matris
```

`mesh.hanging[i].parts` içindeki parçaları çizerken o matrisi ver ve köşe gölgelendiricisinde arabanın kendi matrisinden önce `vgSway(konum, normal, hasar.z, matris)` çağır. `hasar.z` (`DamagePaint::hold`) köşenin ne kadar tutulduğudur: kablonun yuvadaki ucu yerinde kalır, lambadaki ucu sallanır. Fren, gaz, viraj ve kasis farı, tamponu, aralık kapıyı oynatır; bedeli parça başına birkaç işlem. Kullanmazsan parçalar asılı durur, yalnız sallanmaz.

`mesh.litter` yola dökülen cam ve plastik kırıklarıdır: tek mesh, `mesh.bits` her kırığın köşe aralığını, çıktığı yeri ve hızını verir. Stüdyodaki `WreckPlay` onları yay çizdirip yola yatırır (`editor/wreck_play.cpp`, kopyalanabilir). `key` bir sonraki çarpmada aynı kırığı tanımak içindir. İstemezsen `WreckOptions::litter = false`.

### 6. Hasar ayarı

- **Yok:** `hit()` çağrılmaz.
- **Görünür:** 2-4. adımlar; `drive` okunmaz.
- **Gerçekçi:** ayrıca `hasar.drive`: motor gücü (`power`), soğutma (`cooling` 0 ise motor bir dakikada ısınır), düz gitmek için gereken direksiyon (`pull`), ek yuvarlanma direnci (`drag`), teker başına kayma, toe, kamber, patlak, kopuk, dört köşenin lambası.

Kayıt, tekrar ve çevrim içi oyunda mesh taşınmaz: arabanın `seed` sayısını ve çarpmaların listesini (`Impact`) sakla, karşı tarafta aynı sırayla `hit()` çağır. Aynı exe ile sonuç bit bit aynıdır; farklı derleyicilerle küçük farklar çıkabilir. Yavaş çekim için `Impact::snapshots` ara hâlleri de saklar.

### 7. Gölgelendirici

`vg::damageVertexGLSL()` ve `vg::damageFragmentGLSL()` metin döndürür; GLSL 330 ve üstünde, Vulkan GLSL dahil, olduğu gibi çalışır, uniform istemez. Kendi gölgelendiricinin başına ekle ya da satırları kopyala:

```glsl
layout(location = 5) in vec4 hasar;                   // DamagePaint, UNORM8 x 4; sağlam arabada 0
...
if (dot(hasar, vec4(1)) > 0.004)
    vgWear(hasar, yerelKonum, yerelNormal, boyaliSacMi, renk, metallik, puruz, vernik, vernikPuruz, pul);
```

Bu satırlar olmadan araba yine ezilir, yalnız boya yeni gibi kalır. Stüdyo aynı metni kullanır.

## Bedeli

Dört çekirdekli bulut makinesinde, Albanella (LOD0 1,45 milyon, LOD1 597 bin üçgen); duvara tam önden 50, yarım önden 50, arkadan 45, yandan direğe 32 km/s, en hızlı ve en yavaş ölçüm:

| | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| kaba mesh | 230-460 ms | 100-270 ms | 60-110 ms | 30-45 ms |
| tam mesh | 0,6-1,7 sn | 250-700 ms | 110-190 ms | 50-70 ms |
| duvara 50 km/s sonrası üçgen, araba | 1,18 M | 457 bin | 184 bin | 102 bin |
| yola dökülen kırık, üçgen | 10-15 bin | 5-10 bin | yok | yok |

Kırılma biçimleri eklenmeden önce LOD0 tam mesh 1,0 sn, LOD1 0,57 sn idi: en ağır çarpmada kabaca yüzde 20-60 uzadı, hepsi arka plan iş parçacığında. Sarkan parçaların salınımı kare başına bir mikrosaniyenin altında.

- **Hazırlık:** araba tarifi başına 0,3-0,4 sn ve 2-3,5 MB. **Yoldaki her araba:** 0,2-0,4 MB; kopan parçası varsa toplam 0,6-1,3 MB.
- **Çarpma hesabı:** tek çekirdekte 30-300 ms. Uzun süren sürtünmeler üst sınıra yaklaşır.
- **Ezik LOD1 mesh:** 12-21 MB. Sağlam arabanın üçgenleri örneklenerek (instance) çiziliyorsa ezik araba kendi kopyasını ister.
- Kopan parçaların üçgenleri ayrıca sayılır: LOD1'de önden sert çarpmada 100-200 bin.

## Ne kadar gerçek

| Çarpma | Hız | En derin ezik, 44 araba | Ortadaki araba |
|---|---|---|---|
| Duvar, tam önden | 50 km/s | 0,39-0,86 m | 0,64 m |
| Duvar, genişliğin %40'ı | 64 km/s | 0,67-1,24 m | 0,92 m |
| Direk, önden | 40 km/s | 0,43-0,77 m | 0,66 m |
| Direk, yandan | 32 km/s | 0,22-0,85 m | 0,43 m |
| Araba, yandan | 50 km/s | 0,11-0,40 m | 0,20 m |
| Duvar, arkadan | 40 km/s | 0,34-1,00 m | 0,48 m |
| Tavan üstü | 15 km/s | 0,11-0,50 m | 0,21 m |
| İki araba kafa kafaya | 40 + 40 km/s | 0,32-0,66 m | 0,50 m |

Ölçülen 44 araba: elle çizilen 17 araba, 11 tasarım, 16 rastgele araba. Hızlar gerçek çarpma testlerinin hızları ya da onlara yakın; ezik derinlikleri genel bilgiye göre ayarlandı, tek tek test raporlarından doğrulanmadı. Hiçbir araba getirdiğinden fazla enerji yutmaz, uzak uç bir milimetre bile kıpırdamaz.

## Sınama

`crushtest valtorre.vkit araba.vveh...` her arabayı yedi çarpmadan geçirir, aynı arabayla kafa kafaya ve yandan çarpıştırır, aynı üç çarpmayı 12 ayrı şansla, altı çarpmayı da çapraz ve kenardan yineler. Baktıkları:

- **Aynı kalması gereken:** aynı şans ve aynı çarpma bit bit aynı ezik, aynı kırılma, aynı mesh; çarpmamış araba birebir aynı; onarınca yeni araba.
- **Tekrar etmemesi gereken:** 12 ayrı şans en az 6 ayrı sonuç. Denenen 44 arabada yarım önden 45 km/s 36 arabada 12'de 12, en azı 10; arkadan 35 km/s çoğunda 11-12, en azı 6. Eziğin derinliği şansla az oynar.
- **Tampon ucuz kopmaz:** 25 km/s'te duvara 12 çarpmanın en çok 4'ünde kopabilir.
- **Bozukluk:** geçersiz sayı yok, sac dikişleri açılmamış, sarkan parça yola girmiyor, kablo lambasına değiyor, kırıklar tam, salınım durulup bitiyor, kopan her parçanın gövdesi ve kütlesi var, yutulan enerji getirilenden fazla değil, uzak uç yerinde, ezik beklenen aralıkta, ikinci çarpma birikiyor.

44 arabanın hepsi temiz (elle çizilen 17, 11 tasarım, 16 rastgele: `--random 16 5000`); GitHub'da her push'ta bir bölümü çalışır.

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
- **Metal sac yırtılmaz.** Plastik tampon çatlar ve kırılır, ama kaput, kapı, çamurluk gibi tek parça sac ortadan ikiye ayrılmaz; çok yüksek hızda araba bölünmez.
- **Sarkan parça arabanın gövdesine çarpıp sekmez.** Salınım açı sınırlarıyla durur; far tampona santim santim değmez, hızlı sallanırken bir an içine girebilir.
- **Kablo esnemez,** yalnız iki ucu arasında bükülür; koptuğunda ucu yolda sürünmez.
- **Tamponun yırtık kenarı** yakından bakınca düz kesilmiş gibi durabilir.
- **İki arabada her biri ötekini katı sayar,** bu yüzden ezik biçimler birbirine santim santim oturmaz.
- **İçerisi** bükülür ama hava yastığı, sürücü ve kırılan torpido yok.
- Kopan parçaların stüdyodaki düşüşü yalnız gösterim içindir (düz zemin, sürtünme); oyunun kendi fiziği kullanılmalı.
