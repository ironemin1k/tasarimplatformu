# Sürüş: arabalar tam simülasyona hazır

![Araba işbaşında: kollar, yaylar, akslar, direksiyon ve göstergeler](qa/simulasyon/hareket.jpg)

Modüldeki her arabanın (elle çizilen 18 araba, 26 tasarım, rastgele üretilenler) artık üç şeyi daha var:

1. **Sürüş verisi:** kütle ve atalet, tork eğrisi, vites oranları, diferansiyel, yay, amortisör, denge çubuğu, lastik, fren, direksiyon, hava direnci, soğutma, yakıt. Arabanın kendi ölçülerinden ve sınıfından çıkar, tek satır elle yazılmaz.
2. **Hareket eden parçalar:** direksiyon, ibreler, pedallar, silecekler; tekerin arkasında salıncaklar, aks başı, amortisör, yay, rot, aks mili, fren hortumu. Hepsi ayrı parça, hepsi her karede tek matrisle oynar.
3. **Bir sürüş çözücüsü:** oyunun kendi sürüş kodu yoksa olduğu gibi kullanılır, varsa veriyi doğrulamaya yarar.

Tarif dosyası değişmedi: `.vveh` yine 126-135 bayt.

**Stüdyoda denemek için:** sağ panelde **Sürüş**. Tork ve güç eğrisi, 0-100, son hız, duruş mesafesi ve viraj değeri orada. **Sür** arabayı olduğu yerde, silindir üzerindeymiş gibi çalıştırır: kalkış, tam fren, viraj, slalom, yaylandırma ya da bütün kumandaların tek tek dönüşü. Resim için: `AracStudyosu --el 1 --surus viraj:7 --shot resim.png` (viraja girdikten 7 sn sonrası).

![Stüdyodaki Sürüş bölümü](qa/simulasyon/studyo.jpg)

## Oyuna bağlama

| Dosya | İşi |
|---|---|
| `vk_drive` | `driveSpec`: arabanın bütün sürüş verisi; `driveText`: aynısı JSON olarak |
| `vk_motion` | `Rig`: hareket eden her parçanın o karedeki matrisi |
| `vk_drivesim` | `DriveSim`: çözücünün kendisi; `driveReport`: 0-100, fren, viraj sonuçları |
| `vk_chassis` | tekerin arkasındaki parçaları kurar; ayrıca çağrılmaz, `assemble` yapar |

Hiçbiri OpenGL ya da Vulkan istemez.

### 1. Yüklerken, araba başına bir kez

```cpp
#include "vk_drivesim.h"
vg::VehicleMesh mesh = vg::assemble(*kit, spec, g);
vg::DriveSpec veri = vg::driveSpec(spec, mesh);      // ~0,1 sn; LOD1 mesh yeter
vg::DriveSim araba(veri);
vg::Rig iskelet(mesh);                               // 0,1-0,3 sn; çizilecek her LOD için ayrı
araba.place(x, y, z, yon);
```

Oyunun kendi sürüş kodu varsa `DriveSim` gerekmez: `veri` içindeki sayıları oku. Beğenmediğin sayıyı değiştir, çözücü yeni hâliyle çalışır.

### 2. Her karede

```cpp
vg::Controls k; k.throttle = gaz; k.brake = fren; k.steer = direksiyon;      // -1..1, artı sola; vites 0: kendi değiştirir
araba.step(dt, k, yol);                              // yol(x, z): yükseklik, eğim, tutuş; vermezsen düz asfalt
float govde[12]; araba.matrix(govde);                // mesh'in dünyadaki yeri: dönüş satırları + konum
iskelet.pose(araba.motion());
```

- `mesh.parts[i]` için model matrisi: `govde * iskelet.part[i]`. `iskelet.moves[i]` 0 ise yalnız `govde`.
- `k` tekeri için: dönen parçalar `govde * iskelet.wheel[k]`, dönmeyenler (`PK_WHEEL_FIXED`: kaliper) `govde * iskelet.hub[k]`. Sol tekerde (`leftSide`) önce x aynalanır.
- Yay matrisi parçayı boyuna gerer; normalleri ters devriğiyle çarp ya da küçük farkı olduğu gibi bırak.

- Yeni parça adları: `Interior_Steering`, `Interior_Needle_...`, `Interior_Pedal_...`, `Wiper_1`, `Wiper_2`, `Chassis_...`. Oyun parçaları ada göre ayırıyorsa bunları da tanımalı; eskiden hepsi `Interior` ve `Body` içindeydi.
- Ekranlı kabinlerde (ibresi olmayan arabalar) mesh'teki yazı duran bir resimdir. `mesh.screens` her ekranın yerini ve ölçüsünü verir; canlı hızı oyun kendi çizdirir.

Kendi çözücün varsa `MotionState` yapısını kendin doldur: teker başına yaylanma, direksiyon açısı, dönüş, kamber; hız, devir, yakıt, ısı, pedallar, silecek; ibreli saati olan arabada `clock` (günün saati, 0-24; verilmezse ibreler çizildiği yerde durur).

### 3. Kazadan sonra

```cpp
hasar.hit(carpma);                                   // docs/ezilme.md
araba.wreck(hasar);                                  // güç, soğutma, toe, kamber, kopan teker, sızan yağ ve yakıt, yeni kütle ve ağırlık merkezi, yola sürten yer
vg::Rig yeniIskelet(ezikMesh.car);                   // ezik arabada da çalışır: eğilen kol eğik hâliyle hareket eder
vg::WreckBody g = vg::wreckBody(hasar);              // oyunun fiziği için kütle, atalet ve arabanın ezik hâline uyan dışbükey gövdeler
```

`araba.repair()` hepsini geri alır, yaktığı yakıt dışında.

## İçinde ne var

**Çözücü:** gövde altı serbestlik derecesinde, dört teker göbeği ve dört tekerin dönüşü kendi başına, motor kendi devrinde. Lastik kuvveti kayma oranı ve kayma açısıyla birlikte hesaplanır, yükle azalan tutuş, kaymaya başlayınca düşen tutuş, kuvvetin oluşması için gereken yol, ısı ve ıslak zemin dahil. Turbo gecikmesi, tork konvertörü, çift kavrama, kilitli diferansiyel, ABS, çekiş ve denge kontrolü, fren solması, motor freni, hararet, biten yağ ve yakıt var. Adım 1/1000 sn; aynı başlangıç ve aynı kumanda bit bit aynı sürüşü verir.

**Parçalar nasıl hareket eder:** ibre arabanın kendi göstergesinin yazdığı değere göre döner (`Speed_260` 260'a kadar). Direksiyon tekerle kendi oranında döner. Pedal halıya değmeden durur. Silecek camın eğrisini izler ve camın üstünde süpürür. Teker dönünce aks başı, rot ve fren hortumu onunla gider, salıncak iki ucundan bağlı kalır, yay sıkışır, amortisör gövdesine girer.

**Kaput altında:** her arabada gerçekten sürdüğü motor durur. Elle çizilen 16 arabanın sade motor kutuları kalktı; yerine sürüş verisindeki motor (sıralı 4, 5, 6, 8, V6, V8, V12, boksör) emme borusu, egzoz manifoldu, kayış ve kasnaklar, akü, hava filtresi, hortumlar, fren servosu ve kablolarla kuruluyor. Martora ve Ghiro elektrikli: güç elektroniği, turuncu yüksek gerilim kabloları, kompresör.

![Dokuz arabanın kaput altı](qa/simulasyon/motor.jpg)

![Teker sökülünce](qa/simulasyon/teker.jpg)

## Arabaların değerleri

| Araba | Motor | Güç | Kütle | | 0-100 | Son hız | 100'den duruş | Viraj |
|---|---|---|---|---|---|---|---|---|
| Albanella | V6 | 375 kW | 1720 kg | arkadan itiş | 4,22 sn | 305 km/s | 33 m | 1,01 g |
| Bracco | Sıralı 6 | 210 kW | 1540 kg | arkadan itiş | 5,84 sn | 248 km/s | 34 m | 1,03 g |
| Camoscio | Sıralı 6 | 290 kW | 1590 kg | arkadan itiş | 4,66 sn | 278 km/s | 33 m | 1,02 g |
| Cetonia | V12 | 610 kW | 1320 kg | arkadan itiş | 2,95 sn | 348 km/s | 28 m | 1,15 g |
| Cigno | V12 | 450 kW | 2340 kg | arkadan itiş | 5,19 sn | 249 km/s | 37 m | 0,94 g |
| Damigella | Sıralı 4 | 135 kW | 1050 kg | arkadan itiş | 6,47 sn | 218 km/s | 33 m | 1,03 g |
| Falena | Sıralı 8 | 118 kW | 1480 kg | arkadan itiş | 10,63 sn | 183 km/s | 51 m | 0,76 g |
| Garzetta | Sıralı 4 | 90 kW | 1020 kg | arkadan itiş | 9,89 sn | 188 km/s | 52 m | 0,81 g |
| Gheppio | Boksör 6 | 375 kW | 1310 kg | arkadan itiş | 3,07 sn | 314 km/s | 28 m | 1,15 g |
| Ghiro | Elektrikli | 70 kW | 1080 kg | önden çekiş | 11,17 sn | 148 km/s | 40 m | 0,91 g |
| Istrice | Sıralı 4 | 206 kW | 1310 kg | önden çekiş | 5,86 sn | 248 km/s | 34 m | 1,05 g |
| Levriero | V12 | 588 kW | 1645 kg | arkadan itiş | 3,74 sn | 339 km/s | 32 m | 1,01 g |
| Martora | Elektrikli | 250 kW | 2080 kg | dört çeker | 5,36 sn | 199 km/s | 37 m | 0,95 g |
| Montone | V8 | 276 kW | 1640 kg | arkadan itiş | 7,00 sn | 221 km/s | 49 m | 0,83 g |
| Muflone | Sıralı 6 | 280 kW | 2040 kg | dört çeker | 5,57 sn | 248 km/s | 38 m | 0,89 g |
| Pellicano | V6 | 210 kW | 2160 kg | önden çekiş | 7,44 sn | 189 km/s | 39 m | 0,90 g |
| Pettirosso | Sıralı 4 | 52 kW | 780 kg | arkadan itiş | 14,17 sn | 143 km/s | 54 m | 0,78 g |
| Razza | V8 | 530 kW | 1390 kg | arkadan itiş | 2,88 sn | 338 km/s | 28 m | 1,16 g |
| Renna | V8 | 295 kW | 2480 kg | dört çeker | 5,46 sn | 179 km/s | 41 m | 0,82 g |
| Sparviero | V6 | 345 kW | 1660 kg | dört çeker | 4,02 sn | 288 km/s | 33 m | 1,01 g |
| Stambecco | Sıralı 6 | 210 kW | 2050 kg | dört çeker | 7,00 sn | 178 km/s | 47 m | 0,78 g |
| Tasso | Sıralı 5 | 225 kW | 1150 kg | dört çeker | 4,89 sn | 248 km/s | 36 m | 0,96 g |

Değerler arabaların kendi sınıfına göre tahmindir. Her araba `surustest` ile sürüldü: 0-100, 0-200, 402 metre, 100'den duruş, düz virajda en yüksek yanal ivme, 100 km/s'te ani şerit değiştirme. Hepsi kendi sınıfının aralığında ve hiçbiri savrulmuyor.

## Bedeli

Dört çekirdekli bulut makinesinde, tek çekirdek, başka işler çalışırken:

| | |
|---|---|
| Çözücü, bir araba, 60 kare/sn | kare başına 25-41 mikrosaniye |
| `Rig::pose`, bir araba | 2-3 mikrosaniye (37-44 hareketli parça) |
| `driveSpec` | 70-80 ms, yüklerken bir kez |
| `Rig` kurmak | 80-330 ms, yüklerken bir kez |
| `wreckBody` | 7-9 ms, 39-44 dışbükey gövde |
| Sürtünme (`rub`) | kare başına ortalama 0,3-1,3 ms, iş parçacığında çağır |
| Bellek, araba başına | `DriveSim` 2 KB ve tork eğrisi |

Tekerin arkasındaki parçalar LOD0-2'de kurulur, LOD3'te yoktur. Bir arabada LOD0'da 34-77 bin, LOD1'de 20-45 bin, LOD2'de 7-18 bin üçgen; hepsi arabanın yüzde 3-10'u. Uzakta ya da süspansiyonu görünmeyen arabada `Chassis_` ile başlayan parçaları çizme.

## Sınama

- `surustest valtorre.vkit solver`: altı arabada 25'ten çok fizik denetimi (dururken kıpırdamaz, yokuşta kaymaz, aynı sürüş bit bit aynı, enerji yoktan çıkmaz, buzda uzar, tek yanı ıslak yolda döner, patlak lastik çeker, delinen karter motoru dakikalar içinde durdurur, duvara vurmuş araba yolda kalır).
- `surustest valtorre.vkit hand | design | random N`: her arabanın değerleri sınıfının aralığında mı.
- `harekettest valtorre.vkit hand | design | random N`: her parça bütün yolunu gider; hiçbiri başka bir parçaya girmez, bağlantılar kopmaz, teker tam kırık ve tam çökükken kollara değmez.
- `crushtest`: ezik arabada kollar yerinde mi, sürtünme aynı kuvvette aynı izi mi bırakıyor.

## Zayıf kalan ve denenmeyen yerler

- **Oyunda ve gerçek bir ekran kartında denenmedi.**
- **Değerler ölçülmüş bir arabanın değil, sınıfının tahminidir.** Yarış simülasyonu düzeyinde doğruluk için gerçek lastik ve amortisör ölçümü gerekir.
- **Lastik tek temas noktasıyla çalışır.** Kaldırım kenarı gibi keskin basamakta gerçek lastiğin sarması yoktur.
- **Motorun içi hareket etmez:** kayış, kasnak ve fan yerinde durur; motor titremez.
- **Hava yastığı yalnız haber verir** (`Airbag` olayı ve `DriveDamage::airbag`), şişen torbanın mesh'i yok.
- **Sesler yok.** `firing` ve devir motor sesi için hazır.
- Stüdyodaki **Sür** gösterim içindir: araba yerinden gitmez, zemin düz ve kurudur.
