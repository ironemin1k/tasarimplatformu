# Ölçümler

Bütün sayılar bu depodaki `valtorre.vkit` ile (9 prosedürel gövde, 22 Aralık 2026). Hepsi tek komutla yeniden alınır:

```
JOBS=5 sh tools/kontrol.sh valtorre.vkit 6
```

## Far ve ızgara takma (`fittest`)

Her gövdeye 13 far şablonu, 2 rastgele far ve 18 ızgara, 5 farklı sürgü ayarında takılır (gövde başına 157 araç). Takılamayan far ya da ızgara, sacla ya da birbiriyle kesişen parça hatadır.

| | Araç | Takılamayan | Kesişen |
|---|---|---|---|
| LOD0 + LOD1, 9 gövde | 2826 | 0 | 0 |

Far atölyesi (`lamptest 50 1`): 79 far, 0 hatalı, 0 kurulamayan; 20–100 bin üçgen, ortalama 49 bin; kurulum ortalama 327 ms.

## Sürgü taraması (`sweep`)

Yöntem ve hata tanımları README'nin "Tarama testi" bölümünde. Her gövde, her bölge sürgüsü tek başına −1 ve +1'de, hepsi birlikte, bütün sürgüler en uçta ve dönüşümlü, ayrıca 6 rastgele ayarla (gövde başına 75 durum) kurulur.

| Gövde | Durum (LOD1) | Hata | En kötü kenar oranı | En büyük ek yeri açılması | Yeni kesişme | Durum (LOD2, CI) | Hata |
|---|---|---|---|---|---|---|---|
| Sferza | 75 | 0 | 2,13x | 0,062 mm | 0 cm² | 71 | 0 |
| Gemma | 75 | 0 | 2,08x | 0,053 mm | 0 cm² | 71 | 0 |
| Ondina | 75 | 0 | 2,24x | 0,074 mm | 0 cm² | 71 | 0 |
| Lucerna | 75 | 0 | 2,13x | 0,082 mm | 0 cm² | 71 | 0 |
| Solenne | 75 | 0 | 2,03x | 0,062 mm | 0 cm² | 71 | 0 |
| Sovrana | 75 | 0 | 2,15x | 0,068 mm | 0 cm² | 71 | 0 |
| Rocca | 75 | 0 | 2,23x | 0,069 mm | 0 cm² | 71 | 0 |
| Corteo | 75 | 0 | 2,26x | 0,069 mm | 0 cm² | 71 | 0 |
| Ruvera | 75 | 0 | 2,10x | 0,073 mm | 0 cm² | 71 | 0 |

Toplam: LOD1'de 675 durumda 0 hata, LOD2'de 639 durumda 0 hata.

Bu sonuca giden son düzeltmeler:

- Far ve ızgara yuvasının çevresi LOD1 ve LOD2'de sadeleştirilmiyor. Sadeleştirilmiş sac kesilince iğne üçgenler kalıyor, far sacın içine giriyordu (önceki kütüphanede Gemma, Lucerna, Corteo ve Ruvera'de LOD1'de 1–133 takılamayan far).
- Stop, spoyler ve diğer modüller LOD2'de de sadeleştirilmiyor. Sürgüler gövdeyi bükünce kaba üçgenleri 2–10 mm katlanıyor, spoyler bagaj kapağına giriyordu (LOD2'de 7 gövdede 8–12 hata).
- Taban halısı lastiğe yanda 6,5 cm, önde ve arkada 7,5 cm pay bırakıyor (Solenne'de bütün sürgüler en alttayken arka lastiğe 4 cm² değiyordu).

## İç içe geçme (`isect_kit --visible`)

Araç LOD0'da kurulur; her "parça/malzeme" ayrı nesne sayılır. İki üçgen farklı nesnelerdeyse, ortak köşeleri yoksa ve birinin kenarı ötekinin içinden 0,5 mm'den fazla geçiyorsa kesişen çift sayılır. "Görünen": kesişme noktası 96 yönden en az birinde en öndeki yüzeyde (camlar saydam). Her gövde fabrika hâlinde, bütün oranlar en üstte ve en altta kurulur; ayrıca 12 jantın her biri takılır.

| Gövde | Kesişen çift (fabrika / en üst / en alt) | Görünen | Uçta yeni değen parça çifti | Lastik–gövde | Jant–kaliper, 12 jant |
|---|---|---|---|---|---|
| Sferza | 2515 / 4443 / 4129 | 338 / 447 / 454 | 0 | 0 | 0 |
| Gemma | 2102 / 3236 / 3041 | 164 / 238 / 254 | 0 | 0 | 0 |
| Ondina | 2280 / 3499 / 3064 | 275 / 457 / 284 | 0 | 0 | 0 |
| Lucerna | 2050 / 3440 / 3162 | 278 / 387 / 358 | 0 | 0 | 0 |
| Solenne | 2036 / 3386 / 2905 | 394 / 521 / 312 | 0 | 0 | 0 |
| Sovrana | 1997 / 3418 / 3204 | 271 / 535 / 538 | 0 | 0 | 0 |
| Rocca | 1909 / 2847 / 2668 | 132 / 186 / 255 | 0 | 0 | 0 |
| Corteo | 1257 / 2053 / 1942 | 130 / 168 / 252 | 0 | 0 | 0 |
| Ruvera | 1687 / 2898 / 2581 | 211 / 310 / 230 | 2 (stop içi şerit ve kırmızı cam) | 0 | 0 |

Görünen kesişmelerin hemen hepsi bilerek gömülmüş parçalardır (aşağıda `audit`). Lastik ile gövde arasında ve jant ile kaliper arasında hiçbir ayarda kesişme yok.

Önceki sürümün belgelerinde yazan "dışarıdan görünen gövde–gövde 0" değeri ölçülmemişti: `kontrol.sh` o zaman `--visible` ile çalışmıyordu. Bu tablo gerçek ölçümdür.

## Dışarıdan görünen kesişme çizgileri (`audit`)

160 yönden bakılır, 3 ve üstü isabet alan, 4 cm'den yakın noktalar bir küme sayılır.

| Gövde | Üçgen (LOD0) | Görünen küme | İnce üçgen | Alansız üçgen |
|---|---|---|---|---|
| Sferza | 377.577 | 16 | 1469 | 1 |
| Gemma | 400.288 | 9 | 1843 | 0 |
| Ondina | 479.186 | 25 | 709 | 1 |
| Lucerna | 439.946 | 18 | 650 | 4 |
| Solenne | 443.154 | 38 | 761 | 0 |
| Sovrana | 512.045 | 15 | 745 | 0 |
| Rocca | 492.147 | 12 | 508 | 2 |
| Corteo | 413.942 | 7 | 319 | 0 |
| Ruvera | 405.109 | 22 | 361 | 0 |

Kümelerin kaynağı: koltuk dikişleri (deri ve ikinci deri), stop lambasının içindeki şerit ve LED'lerin kırmızı cama değmesi, ayna kapağındaki sinyal şeridi, tampon kromu ile ızgara tabanı, karbon difüzör ile egzoz ucu. Hepsi bir parçanın ötekine bilerek gömüldüğü yerler; görüntüde temiz birleşim çizgisi olarak çıkıyorlar. Gövde sacının başka bir parçaya girdiği küme yok. İnce üçgenler 0,05 mm'den dar, çoğu far ve ızgara kesiğinin çevresinde; ekranda görünmüyorlar.

## Titreyen katmanlar (`audit --zfight`)

İki farklı malzemenin 0,5 mm'den yakın üst üste durduğu, dışarıdan görünen alan (64 yön ortalaması).

| Gövde | Görünüm başına |
|---|---|
| Sferza | 58,9 cm² |
| Gemma | 61,3 cm² |
| Ondina | 65,2 cm² |
| Lucerna | 68,6 cm² |
| Solenne | 73,2 cm² |
| Sovrana | 70,6 cm² |
| Rocca | 67,6 cm² |
| Corteo | 61,2 cm² |
| Ruvera | 65,2 cm² |

Bunun yarısına yakını panel boşluklarının kenarı: boşluğun duvarı ile boya, çizgi kalınlığında bir şeritte aynı derinliğe düşüyor. Kalanın çoğu koltuk dikişleri. Plaka bandı ve çıtalar gibi ayrı duran ince parçalar `kitbuild` tarafından 1 mm kaydırılıyor.

## Normaller (`normcheck`)

Boya, cam ve süs yüzeylerinde normali kendi üçgeninden 25 dereceden fazla sapan köşelerin alan payı. Normaller analitik yüzeyden geldiği için LOD0'da neredeyse sıfır; LOD2–3'te sadeleştirilmiş üçgenlerden geliyor.

| Gövde | Fabrika LOD0 / LOD1 / LOD2 / LOD3 | Oranlar en uçta, LOD0 (en kötüsü) |
|---|---|---|
| Sferza | %0,24 / %0,27 / %0,31 / %4,41 | %0,28 |
| Gemma | %0,16 / %0,18 / %0,23 / %3,41 | %0,20 |
| Ondina | %0,14 / %0,17 / %0,28 / %2,97 | %0,19 |
| Lucerna | %0,22 / %0,24 / %0,31 / %5,16 | %0,31 |
| Solenne | %0,24 / %0,26 / %0,32 / %5,49 | %0,34 |
| Sovrana | %0,19 / %0,22 / %0,26 / %4,25 | %0,25 |
| Rocca | %0,13 / %0,15 / %0,21 / %2,67 | %0,16 |
| Corteo | %0,05 / %0,08 / %0,18 / %1,59 | %0,06 |
| Ruvera | %0,09 / %0,11 / %0,17 / %2,84 | %0,11 |

## Yeniden ölçmek

```
build/fittest valtorre.vkit 2 [gövde#]          # FIT_LOD=1 ile LOD1
build/sweep valtorre.vkit 6 [lod]               # SWEEP_BODY=n ile tek gövde
build/isect_kit valtorre.vkit [gövde#] --visible
build/audit valtorre.vkit [gövde#] [--zfight] [--lod n]
build/normcheck valtorre.vkit [gövde#]
build/lamptest 50 1
```
