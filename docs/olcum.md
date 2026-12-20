# İç içe geçme ölçümü

Araç: `tools/isect_kit.cpp` (`build/isect_kit valtorre.vkit [gövde#] [--visible]`). Ölçüm tarihi: 20 Aralık 2026, bu depodaki `valtorre.vkit`.

## Yöntem

- Araç LOD0'da kurulur; her "parça/malzeme" (ör. `Body/Chrome`, `Door_F_L/Paint_LUC`, `WFL:Rim/...`) ayrı bir nesne sayılır.
- İki üçgen, farklı nesnelerdeyse, ortak köşeleri yoksa ve birinin kenarı ötekinin içinden 0,5 mm'den fazla geçiyorsa **kesişen çift** sayılır.
- "Dışarıdan görünür": kesişme noktası, aracın çevresindeki 96 yönden en az birinde en öndeki yüzeyde mi (camlar ve far camları saydam sayılır).
- Her gövde üç hâlde kurulur: fabrika, bütün oran ayarları en üstte (ön/arka çıkıntı, dingil, genişlik, tavan, yerden yükseklik, jant çapı, dışa açıklık), hepsi en altta. Ayrıca 12 jantın her biri takılır.

## Sonuç

| Gövde | Uçta yeni temas eden parça çifti | Bunların görünen noktası | Lastik–gövde görünen | Jant–kaliper (12 jant) |
|---|---|---|---|---|
| Sferza | 1 (far camı – kısa far) | 14 | 0 | 0 |
| Gemma | 0 | 0 | 0 | 0 |
| Ondina | 0 | 0 | 0 | 0 |
| Lucerna | 1 (stop kromu – stop camı) | 47 | 0 | 0 |
| Solenne | 0 | 0 | 0 | 0 |
| Sovrana | 1 (ön kapı üstü – tavan döşemesi) | 2 | 0 | 0 |
| Rocca | 1 (arka kapı camı – tavan döşemesi) | 4 | 0 | 0 |
| Corteo | 1 (çamurluk içi – kabin halısı) | 0 | 0 | 0 |
| Strale | 0 | 0 | 0 | 0 |

"Yeni temas eden çift", fabrika arabada hiç değmeyen ama ayar en uçtayken değen parça çiftidir. Hepsi fabrika hâlinde birbirine çok yakın duran yüzeyler; sürgüler en uçta değilken görülmediler.

İlk sürümde (formülle üretilen) aynı sayım, ayar değiştirmeden fabrika hâlinde araç başına 13.900–22.800 kesişen çift ve 1.700–3.000 dışarıdan görünen nokta veriyordu; iç mekân arka jantların, cam çıtaları kaportanın içindeydi.

## Modellerin kendi dikişleri

Blender modellerinde parçaların bilerek birbirine gömüldüğü yerler var: krom cam çıtaları gövde sacına, kapı iç kaplaması kapı sacına, ızgara çıtaları ızgara tabanına oturuyor. Bu sayım bunları da kesişme olarak görüyor (fabrika hâlinde araç başına 13.700–33.200 çift, 3.300–14.800 görünen nokta; en çok Lucerna'da krom–boya ve kapı sacı–kapı iç kaplaması). Yakın plan görüntülerde ([yakin_plan.png](img/yakin_plan.png)) bunlar temiz birleşim çizgisi olarak görünüyor, ama hepsi tek tek incelenmedi.

# Normal ölçümü (ön cam ve sütun tırtıkları)

Araç: `tools/normcheck.cpp` (`build/normcheck valtorre.vkit [gövde#]`). Ölçüm tarihi: 20 Aralık 2026.

## Yöntem

- Araç kurulur; boya, cam ve süs (krom, siyah plastik, ızgara, karbon, alüminyum) yüzeylerindeki her üçgenin üç köşesine bakılır.
- Köşenin normali kendi üçgeninin yüzünden 25 dereceden fazla sapıyorsa o köşe **eğik** sayılır: o üçgen olduğundan farklı eğimde gölgelenir. Büyük cam üçgenlerinde ve kıvrık kenarlarda bu, yansımada diş diş görünen tırtık demektir.
- Sonuç, eğik köşelerin bu yüzeylerin alanı içindeki payı (üçgen alanı × eğik köşe sayısı / 3).
- Her gövde fabrika hâlinde ve bütün oran ayarları en üstte ve en altta, LOD0–3'te kurulur.

## Sonuç (fabrika hâli, LOD0 / LOD1 / LOD2 / LOD3, yüzde)

| Gövde | Önce | Şimdi | Şimdi, uç ayarlarda LOD0 (en kötüsü) |
|---|---|---|---|
| Sferza | 4.56 / 4.69 / 5.93 / 8.40 | 0.47 / 0.60 / 1.23 / 3.39 | 0.48 |
| Gemma | 9.14 / 9.18 / 9.89 / 8.22 | 0.12 / 0.16 / 0.68 / 2.45 | 0.12 |
| Ondina | 8.93 / 8.95 / 9.42 / 7.92 | 0.11 / 0.16 / 0.54 / 2.11 | 0.11 |
| Lucerna | 7.43 / 7.49 / 7.95 / 6.97 | 0.10 / 0.13 / 0.52 / 2.57 | 0.10 |
| Solenne | 7.23 / 7.27 / 8.00 / 7.22 | 0.07 / 0.11 / 0.64 / 2.46 | 0.11 |
| Sovrana | 8.31 / 8.35 / 8.45 / 7.63 | 0.07 / 0.12 / 0.50 / 2.08 | 0.08 |
| Rocca | 7.08 / 7.11 / 7.36 / 6.83 | 0.09 / 0.12 / 0.55 / 2.35 | 0.09 |
| Corteo | 6.68 / 6.70 / 6.99 / 6.31 | 0.05 / 0.08 / 0.38 / 1.87 | 0.05 |
| Strale | 7.21 / 7.25 / 7.07 / 6.30 | 0.10 / 0.14 / 0.51 / 2.14 | 0.11 |

Kalan küçük pay gerçekten keskin kenarlardan (45 dereceye yakın kırılmalar) ve LOD2–3'te sadeleştirilmiş üçgenlerden geliyor; LOD3 araç ekranda küçükken kullanıldığı için orada tırtık seçilmiyor. Oran ayarları sonucu değiştirmiyor: bükme normalleri birlikte dönüştürüyor.

Önizlemedeki ikinci neden (üst üste binen camların üçgen sırasıyla karıştırılması) bir ölçümle değil, yakın planlarla kontrol edildi: `docs/img/sutun_once_sonra.png` ve `docs/img/sutun_uc_ayarlar.png`.

# Bölge sürgüleri tarama testi (sürüm 3)

Yöntem ve hata tanımları README'nin "Tarama testi" bölümünde. Komut: `build/sweep valtorre.vkit 4 1` (LOD1, gövde başına 49 sabit + 4 rastgele ayar).

| Gövde | Durum | Hata | En kötü kenar oranı | En büyük ek yeri açılması | Yeni kesişme |
|---|---|---|---|---|---|
| Sferza | 53 | 0 | 1,89x | 0,074 mm | 0 cm² |
| Gemma | 53 | 0 | 2,42x | 0,072 mm | 0 cm² |
| Ondina | 53 | 0 | 2,91x | 0,065 mm | 0 cm² |
| Lucerna | 53 | 0 | 2,13x | 0,059 mm | 0 cm² |
| Solenne | 53 | 0 | 3,16x | 0,060 mm | 0 cm² |
| Sovrana | 53 | 0 | 2,66x | 0,056 mm | 0 cm² |
| Rocca | 53 | 0 | 2,76x | 0,062 mm | 0 cm² |
| Corteo | 53 | 0 | 2,91x | 0,066 mm | 0 cm² |
| Strale | 53 | 0 | 1,99x | 0,060 mm | 0 cm² |

LOD2, 2 rastgele ayar (CI ile aynı): 459 durum, 0 hata.

# Fabrika gövdelerinin denetimi

Komut: `build/audit valtorre.vkit --lod 0` ve `--lod 1`. 160 yönden dışarıdan görünen kesişme noktaları (3+ isabet, 4 cm kümeler), ince (0,05 mm altı) ve alansız üçgenler.

| Gövde | LOD0 nokta | LOD1 nokta | LOD0 ince / alansız |
|---|---|---|---|
| Sferza | 242 | 265 | 3897 / 473 |
| Gemma | 367 | 346 | 374 / 79 |
| Ondina | 347 | 379 | 368 / 75 |
| Lucerna | 348 | 347 | 180 / 127 |
| Solenne | 309 | 313 | 329 / 168 |
| Sovrana | 366 | 360 | 450 / 207 |
| Rocca | 332 | 354 | 296 / 161 |
| Corteo | 483 | 469 | 329 / 288 |
| Strale | 283 | 277 | 495 / 177 |

Bu noktalar Blender modellerinin kendi dikişleri (kapı sacı × girinti, boya × çıta, krom × boya); bölge sürgüleri bunları büyütmüyor (tarama testi "yeni kesişme" 0). Kaynakta düzeltilmeleri gerekiyor.
