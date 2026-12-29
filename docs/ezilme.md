# Ezilme ve parçalanma

![Aynı modül, farklı çarpmalar: elle çizilen arabalar](qa/ezilme/arabalar.jpg)

Modüldeki her araba (elle çizilen 17 araba, 26 tasarım, rastgele üretilenler) çarpınca ezilir ve parçalanır: sac katlanır, boya çatlar ve sıyrılır, camlar çatlar ya da dökülür, lastik patlar. Her parçanın kendi kırılma biçimleri var ve aynı tür çarpma her arabada başka türlü biter: far yalnız çatlayabilir, camı dökülebilir, yuvasına gömülebilir ya da yuvasından çıkıp kablosuyla sallanabilir. Kopan parçanın altından gerçek arabada ne çıkıyorsa o çıkar: köpük, tampon demiri, ezilme kutuları, kondanser ve radyatör, korna, su deposu, kablo tesisatı, kaynaklı iç sac. Tarif dosyası değişmedi: `.vveh` yine 126-135 bayt, eski arabalar çarpmadıkça bit bit aynı.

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
| Kapı, çamurluk, kaput sacı | çok gerildiği yerden yırtılır: bir dudağı içeri göçer, öteki dışa kıvrılır, kenarında çıplak metal ve kalkan boya kalır |
| Süspansiyon | salıncak, rot ve amortisör sıkışınca bükülür, çekilince kopar; teker koparsa aks başı fren hortumuyla kollarından sarkar |
| Ayna | camı çatlar ya da dökülür · boyalı kapağı düşer · katlanır · kablosuyla kapıdan sarkar · kopar |
| Plaka, amblem, marşpiyel, ön dudak, alt koruma, egzoz ucu | bir vidasından ya da ucundan sarkar · kopar |
| Ön ve arka cam | darbe yerinden çatlar, ağın ışın sayısı ve sıklığı değişir · dökülür; yan camlar dağılır |

Bozulan lamba söner; kablosu sağlam kalan, sarkarken bile yanabilir. Farın, camın, tamponun kırıkları yola dökülür. Lambanın oturduğu yerde sac açıksa kopunca kendi yuvası görünür; sacın üstüne oturan lambada yuva o an açılır: kenar contası, vidalar, kablonun çıktığı lastik.

| | |
|---|---|
| ![Farın altı hâli](qa/ezilme/far.jpg) | ![Tamponun altı hâli](qa/ezilme/tampon.jpg) |
| ![Ayna, kapı, kaput](qa/ezilme/diger.jpg) | ![Stop lambaları](qa/ezilme/stop.jpg) |

## Kırılınca altından ne çıkar

![Önü, arkası ve yanı açılmış arabalar](qa/ezilme/alt_katman.jpg)

![Aynı çarpma, aynı açı: solda önceki sürüm, sağda bu sürüm](qa/ezilme/once_sonra.jpg)

Her arabanın içi o arabanın kendi boşluğuna göre kurulur: kabuğun iç yüzü 2,5 cm'lik karelerle ölçülür, hiçbir parça sağlam arabada dışarı taşmaz. Aynı araba hep aynı içe sahiptir, iki ayrı araba farklı olabilir (alüminyum ya da siyah presli çelik demir, siyah, gri ya da beyaz köpük, plastik ya da sac ön taşıyıcı).

| Yer | Ne var |
|---|---|
| Ön | parçalı köpük, tampon demiri ve çeki gözü yuvası, boncuklu ezilme kutuları, cıvatalı ayaklar, şasi kolları, kaburgalı plastik taşıyıcı, hava yönlendiriciler, kondanser (yassı borular, petek, toplayıcılar, kurutucu tüp, borular), radyatör (kenedi, deposu, hortumları ve kelepçeleri), fan, kaput kilidi ve teli, iki korna, su deposu ve pompası, oluklu kablo tesisatı, klipsler, renkli soketler, etiketler |
| Far ve stop yuvası | gövde renginde presli sac, punta kaynakları, dolgu macunu, plastik braket, kablonun çıktığı delik ve boşta kalan soket |
| Çamurluk altı | kapı menteşe direği, iki menteşe, kapı kablosunun körüğü, teker üstü kutu kol, çamurluk braketleri, iç sac |
| Arka | köpük, tampon demiri, kaynaklı ve macunlu arka sac, havalandırma kapakları, lastik tapalar, kablolar, paslanmış susturucu, askı lastikleri |

**Ezilirken her malzeme kendi gibi davranır.** Sac katlanır; demir, boru ve kablonun kesiti bozulmaz, düz boylara ayrılıp aralarından keskin bükülür; korna, kilit, menteşe gibi sert parçalar bütün olarak taşınır; köpük ve kaburgalı plastik bükülmez, kırılır, bir bölümü yola dökülür; susturucu ince sac kutu gibi ezilir; kondanser, radyatör ve fan üst üste kalarak ezilir, iç içe geçmez. Tekerin üstüne itilen tampon köşesi ve çamurluk davlumbazı orada kopar.

**Alt katman boyanın üstüne çıkmaz.** Kaput keçesi, iç sac ve panel kenarı ezilme bitince boyalı sacın son hâline göre tek tek denetlenir: önüne geçen nokta sacın arkasına alınır, sacın iki yüzünün birbirine değdiği çok dar katlarda alt katman kaldırılır. Denenen dört arabada kaputun altından boyayı kesen üçgen sayısı 511-1122'den en çok dörde indi.

**Yüzeyler:** boya, katın sırtında köşeli pullar hâlinde çatlar ve dökülür; altından önce astar, sonra sacda çıplak metal, plastik parçada siyah plastik çıkar. Astarın koyuluğu arabanın rengine uyar. Tampon kabuğunun içi ham siyah plastik, sac parçanın arkası mat astarlıdır. Kırık kenarlarda boya kenardan geri atar.

## Oyuna bağlama

On parça var, hepsi `core/` içinde, motordan bağımsız C++17, OpenGL ya da Vulkan istemez:

| Dosya | İşi |
|---|---|
| `vk_crush` | arabanın taşıyıcı iskeleti ve çarpma hesabı; sonuç sağlam arabadan ezik arabaya giden tek bir harita |
| `vk_crash` | bağlantılar, camlar, lamba, lastik, motor; hangi parça ne zaman kopar |
| `vk_inner`, `vk_under` | kopan parçanın arkasında görünen her şey: `vk_under` parçaları yapar (köpük, demir, soğutucular, kablolar...), `vk_inner` arabaya yerleştirir |
| `vk_fate` | her parçanın nasıl kırıldığı: çatlayan, sarkan, sürünen, bölünen, kopan |
| `vk_wreck`, `vk_break` | ezik arabanın çizilecek mesh'i, istenen LOD için; cam kırıkları, yırtık, kablo, lamba yuvası |
| `vk_sway` | sarkan parçaların salınımı |
| `vk_rub` | duvara, bariyere sürtünürken çizilme ve ezilme; kazadan sonra arabanın kütlesi ve çarpışma gövdesi |
| `vk_wreck_rig` | ezik arabada süspansiyon kolları, direksiyon, pedallar: eğilir, kopar, yine hareket eder |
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

**Sürtünme.** Araba duvara, bariyere ya da başka arabaya yaslanıp kayarken `hit()` değil, her karede `rub()` çağır; fizik motorunun bildirdiği temas noktası, yönü ve kuvveti yeter:

```cpp
vg::Rub s; /* s.pos, s.normal (arabanın içine doğru), s.slide */ s.force = temasKuvveti; s.seconds = dt;
bool meshEski = false; auto olaylar = hasar.rub(s, &meshEski);      // iz ve ezik birikir
if (meshEski) /* wreckMesh'i arka planda yenile: hafif sürtünmenin ilk saniyesinde beş kez, ağırda 5-20 kez, sonra gittikçe seyrek */;
```

3 kN'luk bir sürtünme yalnız boyayı çizer. 12 kN'da kapının dış sacı 3 cm kadar içeri gider ve kapı demirine dayanır; alçak arabalarda 45 kN da bunu değiştirmez, yüksek kasalı arabalarda ezik 20-25 cm'ye varır. Aynı kuvvetle sürmeye devam etmek eziği büyütmez.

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
| `SheetTorn` | metal yırtılma sesi, kıvılcım; yırtığın kendisi mesh'te |
| `OilLeak`, `FuelLeak` | yola akan yağ ya da yakıt izi; saniyede kaç litre aktığı `hasar.drive.oil`, `.fuel` |
| `Airbag` | patlama sesi ve toz; hangisi olduğu `hasar.drive.airbag`. Şişen torbanın mesh'i yok |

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
- **Gerçekçi:** ayrıca `hasar.drive`: motor gücü (`power`), soğutma (`cooling` 0 ise motor bir dakikada ısınır), düz gitmek için gereken direksiyon (`pull`), ek yuvarlanma direnci (`drag`), teker başına kayma, toe, kamber, patlak, kopuk, dört köşenin lambası, sızan yağ ve yakıt, akü ve marş. Oyunun kendi sürüş kodu yoksa hepsini `DriveSim::wreck(hasar)` uygular, bak: [surus.md](surus.md).

Kayıt, tekrar ve çevrim içi oyunda mesh taşınmaz: arabanın `seed` sayısını ve çarpmaların listesini (`Impact`) sakla, karşı tarafta aynı sırayla `hit()` çağır. Aynı exe ile sonuç bit bit aynıdır; farklı derleyicilerle küçük farklar çıkabilir. Yavaş çekim için `Impact::snapshots` ara hâlleri de saklar.

### 7. Gölgelendirici

`vg::damageVertexGLSL()` ve `vg::damageFragmentGLSL()` metin döndürür; GLSL 330 ve üstünde, Vulkan GLSL dahil, olduğu gibi çalışır, uniform istemez. Kendi gölgelendiricinin başına ekle ya da satırları kopyala:

```glsl
layout(location = 5) in vec4 hasar;                   // DamagePaint, UNORM8 x 4; sağlam arabada 0
...
if (dot(hasar, vec4(1)) > 0.004)
    vgWear(hasar, yerelKonum, yerelNormal, kabuk, renk, metallik, puruz, vernik, vernikPuruz, pul);
```

`kabuk`: boyalı sacda 1, boyalı plastikte 2, kalan her malzemede 0. Hangi parçanın plastik olduğunu `vg::plasticPiece(parcaAdi)` söyler. Eski çağrı (true/false) da çalışır, o zaman tamponun altından plastik yerine metal çıkar. Ezik arabada panelin arka yüzü de görünür; `vgWear` öncesine şunu ekle:

```glsl
if (kabuk > 0 && vgBehind(normal, konum, kameraya)) { vgInside(yerelKonum, kabuk, renk, metallik, puruz, vernik, pul); kabuk = 0; }
```

**İç parçaların dokusu.** `Crash_...` ve `Broken_...` malzemelerinin kendi desenleri var (çekme alüminyum, kaba boya, kalıp plastiği, köpük taneleri, petek, döküm, pas, keçe, folyo, kırık yüzü): `detailKind(malzeme)` ve `detailTexture(tur)` öteki malzemelerde olduğu gibi çalışır, `tone` haritasını da kullan. Oyun mesh'i `applyDetailUVs` ile hazırlıyorsa `WreckOptions::detailUV = true` ver, eklenen parçalar da doku koordinatı alır.

Bu satırlar olmadan araba yine ezilir, yalnız boya yeni gibi kalır. Stüdyo aynı metni kullanır.

## Bedeli

Dört çekirdekli bulut makinesinde, Albanella (LOD0 1,45 milyon, LOD1 597 bin üçgen); duvara tam önden 50, yarım önden 50, arkadan 45, yandan direğe 32 km/s, en hızlı ve en yavaş ölçüm:

| | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| kaba mesh | 270-710 ms | 120-340 ms | 65-140 ms | 40-60 ms |
| tam mesh | 0,7-2,2 sn | 280-1010 ms | 135-230 ms | 70-90 ms |
| duvara 50 km/s sonrası üçgen, araba | 1,27 M | 474 bin | 185 bin | 102 bin |
| kopan parçanın altındaki yapı, üçgen (ön ve arka birlikte) | 160-180 bin | 39-44 bin | 4-4,5 bin | 1,5-2 bin |
| yola dökülen kırık, üçgen | 11-15 bin | 5-10 bin | yok | yok |

Yeni alt katmanlar tam meshi çarpmaya göre yüzde 1-20 uzattı: aynı makinede bir önceki sürüm aynı dört çarpmada LOD0 için 0,7-2,1 sn, LOD1 için 280-840 ms sürüyor.
Hepsi arka plan iş parçacığında çalışır. Sarkan parçaların salınımı kare başına bir mikrosaniyenin altında.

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
- **BeamNG gibi sürekli yumuşak gövde değil.** Çarpma bir seferde hesaplanır, sonra araba yine katı bir cisim olarak sürülür. Oyun her sert temas için yeni bir `hit()`, sürtünürken her karede `rub()` göndermeli. Çarpışma gövdesini kazadan sonra `wreckBody(hasar)` ile yenile.
- **Yandan araba çarpması biraz sert:** gerçek kapılar bu hızda daha çok içeri girebilir.
- **Sac yırtılır ama parça parça olmaz.** Kapıda, çamurlukta, kaputta en çok iki yırtık açılır; panel ortadan ikiye ayrılmaz, çok yüksek hızda araba bölünmez.
- **Sarkan parça arabanın gövdesine çarpıp sekmez.** Dururken gövdeye yaslanır, ama salınım açı sınırlarıyla durur; far tampona santim santim değmez, hızlı sallanırken bir an içine girebilir.
- **Kablo esnemez,** yalnız iki ucu arasında bükülür; koptuğunda ucu yolda sürünmez.
- **İç parçalar elle çizilmiş değil, ölçüye göre kurulmuş.** Yeri ve biçimi gerçek arabalara benzer ama belli bir markanın parçası değildir; dokuları bilgisayarda üretildi, taranmadı.
- **İç parçalar birbirine çarpmaz.** Köpük, demir ve soğutucular aynı ezilme haritasını izler; çok sert çarpmada iki parça birkaç milimetre iç içe girebilir. Akan su, yağ ve yakıt yalnız olay olarak bildirilir, damlayan sıvının kendisi yok.
- **İki arabada her biri ötekini katı sayar,** bu yüzden ezik biçimler birbirine santim santim oturmaz.
- **İçerisi** bükülür ama şişen hava yastığı, sürücü ve kırılan torpido yok.
- Kopan parçaların stüdyodaki düşüşü yalnız gösterim içindir (düz zemin, sürtünme); oyunun kendi fiziği kullanılmalı.
