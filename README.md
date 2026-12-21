# Valtorre Araç Stüdyosu

Vulkan / C++ oyunları için araç tasarım platformu. Kullanıcı birkaç tıkla araç tasarlar; oyuna giden araç dosyası **yaklaşık 66 bayt** olur. Oyun aracı yükleme anında, oyunla bir kez gelen ortak parça kütüphanesinden (`valtorre.vkit`, 13,8 MB) kurar.

![Editör: araca tıklanan bölge turuncu yanar, sürgüleri solda açılır](docs/img/editor_bolgeler.png)

![Lucerna: fabrika, bölge sürgüleriyle alçak ve yatık, dik ve yüksek](docs/img/bolge_ornek.png)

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

- **Gövdeler kendi üreticimizden:** 9 gövde `tools/blender_gen/` ile analitik, tek parça bir yüzeyden üretiliyor. Oranlar gerçek araçlardan ölçülen sınırlar içinde kendini düzelten bir çözücüden geçiyor; cam, kapı, kaput ve bagaj çizgileri kısıtlı üçgenlemeyle düzgün eğriler; paneller 10 mm sac kalınlığında ve kenarları kapalı; iç mekân dolu. Yöntem ve oran tablosu: [docs/oranlar.md](docs/oranlar.md). Gövde, cam, kapılar, kaput, bagaj, kokpit, alt takım, lastik ve fren ayrı parçalar; modüllerle birlikte araba başına 230–350 bin üçgen (LOD0).
- **Oranlar tek bir bükmeyle değişir:** ön/arka çıkıntı, dingil mesafesi, genişlik, tavan yüksekliği ve yerden yükseklik bütün araca aynı anda uygulanan, her eksende sürekli artan (tersinir) bir bükmeyle değişir. Böyle bir bükme, birbirine değmeyen iki yüzeyi birbirine değdiremez. Tekerleklerin çevresinde bükmenin eğimi 1 olduğu için teker yuvaları tam yuvarlak kalır.
- **Jantlar kütüphaneden:** 9 aracın jantı ve 3 mod jant her gövdeye takılabilir; jant o aracın lastiğine ve frenine göre ölçeklenir, kaliperin içine girecekse kol yüzü dışa çekilir.
- **Renkler:** boya (5 tip), jant, kaliper, krom süsler, cam koyuluğu, döşeme.

## Sürüm 3: bölge bölge düzenleme

Aracın her yeri kendi sürgüleriyle eğilip bükülür. 12 bölge, 22 yeni sürgü (oranlar, tekerlek ve renk ayarları da bölgelerin altında):

| Bölge | Sürgüler |
|---|---|
| Burun | yükseklik, genişlik, eğim, ön çıkıntı |
| Kaput | yükseklik, kubbe |
| Farlar | yükseklik, boy |
| Ön cam ve tavan | ön cam eğimi, tavan kavisi, kabin daralması, tavan yüksekliği, cam koyuluğu |
| Arka cam | arka cam eğimi |
| Yanlar | omuz çizgisi, kapı oyuğu, eşik yüksekliği, dingil, genişlik, yerden yükseklik |
| Ön / arka çamurluk | çamurluk şişkinliği, tekerlek dışa açıklığı |
| Bagaj ve kuyruk | bagaj yüksekliği, kuyruk genişliği, eğimi ve yüksekliği, arka çıkıntı |
| Stoplar | yükseklik, boy |
| Tekerlekler, İç mekân | jant çapı, renkler, döşeme |

**Araca tıklayınca:** tıklanan yerin bölgesi turuncu yanar ve sol menüde o bölgenin sürgüleri açılır; menüden de seçilebilir. Sürgünün yanında o gövdede gerçekte kaç santim oynattığı yazar; sürgüye çift tık onu fabrika hâline döndürür.

**Neden bozulmuyor:** Bütün sürgüler aracın tamamına uygulanan tek bir yumuşak kaydırma alanına katkı verir. Boya, cam, çıtalar, farlar, aynalar, kapılar ve iç mekân aynı alanla hareket eder; ayna kapısından, cam çıtası camdan ayrılmaz. Alanın her noktadaki gerilmesi 1'in altında tutulduğu sürece, birbirine değmeyen iki yüzey birbirinin içine giremez ve hiçbir yüzey kendi üstüne katlanamaz (matematiksel olarak: p → p + d(p) eşlemesi bire bir olur). Her gövde açılırken her sürgünün o gövdedeki gerilmesi bir ızgarada ölçülür; sürgünün menzili bu ölçüme göre belirlenir (tek başına en fazla 0,45). Birkaç sürgü aynı yeri birlikte gererse toplam 0,7'yi geçmesin diye hepsi birlikte kısılır ve editör bunu yazar. Lastiklerin çevresinde alan sıfıra iner: teker yuvaları ve tekerlekler yerinde kalır.

**Düz üçgen sorunu:** Kaydırma alanı kavisli, modelin üçgenleri düz. Büyük bir üçgen yalnızca köşelerinden taşınırsa kavisi kesip geçer. `vg::assemble` her kenarın ortasında ve çeyreklerinde alanın kavisini ölçer ve kavisten 0,1 mm'den (LOD0; her LOD'da iki katı) fazla sapan kenarları böler. 25 cm'den uzun kenarlar her durumda bölünür (büyük düz paneller ancak böyle kavise uyar). Karar yalnızca kenarın iki ucuna bağlı olduğu için komşu üçgenler ve komşu parçaların ortak kenarları aynı şekilde bölünür, çatlak açılmaz (açık kenarların toplam uzunluğu ölçülerek doğrulandı). Fabrika hâlinde hiçbir şey bölünmez; Gemma LOD0'da bütün bölge sürgüleri 0,3'teyken üçgen sayısı %15, en uçtayken %45 artar.

## Tarama testi

`tools/sweep.cpp` her gövdeyi 49 ayarla kurar ve fabrika aracıyla üçgen üçgen karşılaştırır: her bölge sürgüsü tek başına −1 ve +1'de, bütün bölge sürgüleri birlikte +1 ve −1'de, bütün sürgüler (oranlar ve jant dahil) en üstte, en altta ve dönüşümlü, ayrıca istenen sayıda rastgele ayar (yarısı rastgele köşeler). Hata sayılanlar:

- **Katlanma:** fabrikada en az 0,5 mm eninde olup yönü 0,2 mm'den fazla dönen üçgen.
- **Esneme:** kenarı 3 katından uzun ya da 0,3 katından kısa olan üçgen.
- **Açılma:** fabrikada aynı noktada duran iki köşenin (ek yeri, camın contası) 0,5 mm'den fazla ayrılması.
- **Yeni kesişme:** iki parçanın fabrikada kesişmedikleri bir yerde birbirinin içinden geçmesi; 1 cm'lik hücrelerle, fabrika gövdesi üzerindeki yerine göre karşılaştırılır. Bir parça çifti için 3 hücre ve üstü hata.
- **Yer:** gövdenin yere 2 cm'den fazla yaklaşması.

Modelin kendisinde 1 mm'den yakın üst üste duran yüzeyler (ör. kapı sacı ile iç kaplama) her türlü bükmede hangisinin önde kalacağını değiştirir; bunlar ayrı sayılır ve modelin kendi hatası olarak denetimde listelenir.

Sonuç (LOD1, 4 rastgele ayarla gövde başına 53 durum, toplam 477 durum):

| Gövde | Durum | Hata | En kötü kenar oranı | En büyük ek yeri açılması | Yeni kesişme | Modelin üst üste binen yüzeylerinde |
|---|---|---|---|---|---|---|
| Sferza | 53 | 0 | 1,89x | 0,074 mm | 0 cm² | 966 cm² |
| Gemma | 53 | 0 | 2,40x | 0,072 mm | 0 cm² | 840 cm² |
| Ondina | 53 | 0 | 2,92x | 0,065 mm | 0 cm² | 898 cm² |
| Lucerna | 53 | 0 | 2,14x | 0,055 mm | 0 cm² | 639 cm² |
| Solenne | 53 | 0 | 3,17x | 0,060 mm | 0 cm² | 693 cm² |
| Sovrana | 53 | 0 | 2,62x | 0,069 mm | 0 cm² | 757 cm² |
| Rocca | 53 | 0 | 2,76x | 0,075 mm | 0 cm² | 491 cm² |
| Corteo | 53 | 0 | 2,94x | 0,061 mm | 0 cm² | 501 cm² |
| Strale | 53 | 0 | 1,96x | 0,060 mm | 0 cm² | 368 cm² |

En kötü kenar oranı, bir kenarın fabrikadaki boyuna göre en çok ne kadar uzadığı ya da kısaldığı (Solenne'deki 3,17x: kenar 0,32 katına kısalmış); sınır 3x ve 0,3x. CI aynı testi LOD2'de 2 rastgele ayarla her gönderimde koşuyor (459 durum, 0 hata).

Bu sonuca giden iki düzeltme:

- **Büyük düz paneller:** Taban halısı gibi 2 metrelik tek üçgenler, sürgü yalnızca bir köşesini oynattığında eğilip yakınındaki konsolun içinden geçiyordu. Uyarlamalı inceltme bir kenarı ikiye bölünce karşı köşeye yeni uzun kenarlar doğduğu için bu panellerde hiç yakınsamıyordu. Artık 25 cm'den uzun her kenar bölünüyor, ardından eğrilik testi devam ediyor.
- **Tekerleğe giren halı:** 8 filo gövdesinde taban halısı fabrikada arka lastiğin içine giriyordu (gövde sacı gizlediği için görünmüyordu). Oranlar değişince lastik halıya göre kaydığı için kesişme büyüyordu. `kitbuild` halıyı her lastiğin 3 cm dışına kadar kesiyor. Koltuklar ve kaplamalar kesilmiyor, çünkü pencereden görünüyorlar.

## Fabrika gövdelerinin denetimi

`tools/audit.cpp` her gövdeyi fabrika hâlinde kurar ve iki tür hatayı ölçer.

**Titreyen katmanlar** (`--zfight`): iki farklı malzemenin aynı yerde yarım milimetreden yakın üst üste durduğu yüzeyler. Derinlik tamponu bunları birbirinden ayıramaz; oyunda uzaktan bakınca titrer ya da alttaki renk yer yer üste çıkar (plaka bandı, kapı ve bagaj çıtaları, krom süsler, koltuk tabanları). Yerin üstünden bakan 64 yönden, her yönde kaç cm² böyle göründüğü:

| Gövde | Önce | Sonra |
|---|---|---|
| Sferza | 80 cm² | 74 cm² |
| Gemma | 89 cm² | 70 cm² |
| Ondina | 87 cm² | 70 cm² |
| Lucerna | 101 cm² | 76 cm² |
| Solenne | 94 cm² | 65 cm² |
| Sovrana | 126 cm² | 100 cm² |
| Rocca | 75 cm² | 55 cm² |
| Corteo | 147 cm² | 96 cm² |
| Strale | 374 cm² | 63 cm² |
| **Toplam** | **1173 cm²** | **669 cm²** (%43 az) |

![Titreyen katmanlar kırmızı: Gemma ve Strale, önce ve sonra](docs/img/titreme_once_sonra.png)

Düzeltme `tools/kitbuild.cpp` içinde, kütüphane kurulurken:

- Başka bir yüzeyin yarım milimetre yakınında duran her serbest parça (plaka bandı, çıta, süs, yazı) bütün hâlinde, zaten durduğu tarafa 1 mm kaydırılır. Parça kendi normali boyunca kaydığı için şekli değişmez. 9 gövdede 647 parça kaydı.
- Komşusuna köşeden kaynaklı parçalar kaydırılmaz, çünkü kayınca aralarında çatlak açılır (9 gövdede 295 parça). Kalan titreme alanının çoğu bunlar: kapı kenarlarında kapı sacı, kapı içi kaplama ve siyah girinti aynı yüzeyde birleşiyor.
- Strale'de koltuk tabanları kabin tabanına bastırılınca tabanla aynı düzlemde kalıyordu; o yüzeyler artık atılıyor (taban zaten örtüyor).
- Tekerleğe giren taban halısı kesiliyor (yukarıda).

**Kesişme çizgileri** (varsayılan): bir yüzeyin diğerine açıyla girdiği, dışarıdan görünen çizgiler. 160 yönden bakılıyor, 4 cm'den yakın isabetler bir nokta sayılıyor:

| Gövde | Üçgen | Görünen kesişme noktası | İnce üçgen | Alansız üçgen |
|---|---|---|---|---|
| Sferza | 630.236 | 278 | 4143 | 561 |
| Gemma | 379.616 | 359 | 339 | 74 |
| Ondina | 381.712 | 352 | 314 | 69 |
| Lucerna | 441.633 | 356 | 190 | 121 |
| Solenne | 510.542 | 331 | 366 | 166 |
| Sovrana | 472.846 | 390 | 244 | 139 |
| Rocca | 410.348 | 312 | 279 | 119 |
| Corteo | 481.283 | 454 | 266 | 116 |
| Strale | 361.759 | 285 | 226 | 78 |

Bunların çoğu çıta kenarının boyaya, kapı sacının girintiye açıyla girdiği yerler; görüntüde temiz bir çizgi olarak çıkıyorlar ve titremiyorlar. Bunları da ayırmak için kesişen köşeleri 1 mm geri itmeyi denedim: sayı %35–48 düştü, ama yakın planda boyada göçükler ve krom çıtalarda tırtıklar çıktı. Görüntüyü bozduğu için bu yolu bıraktım; bunlar ancak Blender'da parça kenarları elle düzeltilerek sıfırlanır.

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
| **Bölgeler** | Araca tıkla: o bölge turuncu yanar, sürgüleri açılır. 12 bölge, her birinin kendi sürgüleri; "bu bölgeyi fabrika hâline döndür" |
| **Oranlar** | "Hızlı oran" düğmeleri (Sportiflik, Boy, Arazi duruşu, Kabin) ve ön çıkıntı, dingil, arka çıkıntı, genişlik, tavan, yerden yükseklik sürgüleri |
| **Tekerlek** | 12 jant (görselli), jant çapı (lastik dış çapı aynı kalır), dışa açıklık, jant ve kaliper rengi |
| **Renk** | İtalyan paleti + özel renk, boya tipi, krom süsler, cam koyuluğu, döşeme |
| **Tümü** | Bütün ayarlar |
| **Far** | Far atölyesi: gerçek ölçülü şablonlar, şekil ve serbest çizim, iç parçalar (aşağıda) |

Alt çubuk: Stüdyo / Toscana / Gece ışığı, farlar, fren lambası, kapı-kaput-bagaj açma, döndürme, kamera açıları, 1920×1080 fotoğraf. Fare: araca tek tık bölge seçer, sol tuşla sürükle döndür, sağ tuş yükseklik, tekerlek yakınlaştır, çift tık sıfırla. Sürgü oynarken önizleme LOD2'de, bırakınca LOD0'da kurulur. `Ctrl+Z` / `Ctrl+Y` geri al / yinele, `Ctrl+S` kaydet.

## Far atölyesi (oyunun içinde, Blender'sız)

![Far atölyesi: solda gerçek ölçülü çizim (10 mm ızgara) ve şekil sürgüleri, ortada aynı farın 3B hali](docs/img/far_atolyesi.png)

Stüdyonun **Far** sekmesi. Far Blender'da değil, platformun kendi C++ çekirdeğinde (`core/vk_lamp.*`) kuruluyor; oyun da aynı kodu kullanıyor. Oyuna giden şey farın tarifi: **`.vfar`, 100–250 bayt**. Oyun yüklerken bu tariften camı, kasayı, iç parçaları ve kaportaya açılacak yuvayı kendisi kurar (bir far 40–500 ms).

**Gerçek ölçüden başla.** 13 hazır şablon:

| Şablon | Ön yüz | Kaynak |
|---|---|---|
| Yuvarlak 7 inç | 178 mm çap | SAE standart sealed-beam |
| Dörtlü yuvarlak 5¾ inç | 146 mm çap, iki far | SAE standart sealed-beam |
| Dikdörtgen | 200 × 142 mm | SAE J1132 (1976) |
| Dörtlü dikdörtgen | 165 × 100 mm, iki far | SAE standart sealed-beam |
| 90'lar sedan, 2000'ler badem projektör, 2010'lar LED sedan, 2020'ler ince şerit + alt far, SUV kare, Spor çapraz, Bumerang, Pikap dikey, Ok (V) | 360–680 mm boy, 140–270 mm yükseklik | **tahmini**: modern farların ön yüz ölçüsü için güvenilir bir kaynak bulamadım, satış ilanlarında yalnızca kutu ölçüsü var |

Projektör merceği 40–80 mm (HELLA), çanak, LED, şerit ölçüleri de gerçek aralıklarda tutuluyor. Eski standart farların ölçüleri: [headlightsdepot](https://www.headlightsdepot.com/headlights-101), [SAE J1132](https://saemobilus.sae.org/standards/j1132_197601-142-mm-200-mm-sealed-beam-headlamp-unit); mercek ve far yüksekliği: [HELLA](https://www.hella.com/techworld/us/technical/automotive-lighting/headlights/).

**Şekil.** 12 aile (bant, çapraz, bumerang, kanca, iç L, dikey, ok, damla, iki kat, yuvarlak, ikiz yuvarlak, köşeli) ve her birinin kendi sürgüleri (boy, uç yükseklikleri, eğim, bacak, büküm, uç kesim açıları...), hepsi milimetre olarak. **Serbest çizim**: "Serbest çizime çevir" o anki şekli noktalara çevirir; noktayı sürükle, çizginin yanına çift tıkla nokta ekle, sağ tıkla sil, "İkinci parça ekle" ile ayrı bir açıklık ekle. Köşeler kasa ve yuva için gereken en küçük yarıçapa (9,5 mm) kendiliğinden yuvarlanır. Ayrıca dış ucun geriye kıvrılması, camın dikey kavisi, kasa derinliği, cam kenarındaki siyah baskı.

**İç parçalar** gruplar hâlinde: projektör, çanak, hücre, matris LED, LED nokta, kristal, çip, ışık bıçağı, şerit (ışık kılavuzu), kanat, halka. Her grubun türü, işlevi (gündüz, kısa, uzun, kısa+uzun, sinyal, süs), dizilimi (sıra, kenar boyu, tek), sayısı, sıra sayısı, başlangıç-bitiş yeri, yukarı-aşağı yeri, boyu (mm), açısı, stili var. Parçalar sığma kurallarıyla yerleşir: cam kenarına ve birbirine en az 2 mm; sığmayan önce %85, %70, %55'e küçülür, yine sığmazsa konmaz ve panel kaç parçanın sığmadığını yazar. Kısa far hiç sığmazsa öne küçük kısa far hücreleri kendiliğinden eklenir.

**Rastgele / Aynı şekil, yeni iç / Karıştır**: tohumlu rastgele far; şekli tutup iç parçaları yeniler; bu farı rastgele bir farla %35 karıştırır. Geri al / yinele (`Ctrl+Z` / `Ctrl+Y`), `Ctrl+S` kaydet. "Kaporta" kutusu farın etrafına aracın boyasında bir kaporta parçası koyar (yalnızca görünüm). Kayıtlar `araclar/farlar/` altına; "Blender (.glb)" sol ve sağ farı birlikte yazar.

![2010'lar LED sedan](docs/img/far_2010.png)

![Spor çapraz](docs/img/far_capraz.png)

**Ölçüm.** `tools/lamptest` 13 şablonu, rastgele ve karışık farları kurup her parçayı her parçayla kesişme için tarar (0,2 mm), cam, kasa ve iç parçaların kapalı olduğuna, her farda kısa far olduğuna ve `.vfar` dosyasının geri okunduğuna bakar. 546 farda: 0 kesişme, 0 açık kenar, 0 kurulamayan far; 16–100 bin üçgen, ortalama 50 bin; kurulum ortalama 170 ms, en uzun ~500 ms. CI her push'ta 173 far ile çalıştırır.

**Oyunda:**

```cpp
#include "vk_lamp.h"

vg::LampSpec far;
vg::loadLampFile("araclar/farlar/Benim farim.vfar", far);
vg::LampBuild b;
vg::buildLamp(far, b);            // iş parçacığında çalıştırılabilir
// b.mesh.parts: Headlamp_Lens_L, Headlamp_Housing_L, Lamp_Low_L, Lamp_DRL_L, ... ve Bay_Headlamp_L (kaportadaki yuva)
// b.cutLines: kaportanın kesileceği çizgi; b.size: genişlik, yükseklik, derinlik (m)
// Sol far böyle; sağ far için X'i aynala ve üçgen sırasını çevir.
```

Koordinatlar araçla aynı (metre, +Y yukarı, far +Z'ye bakar, dış ucu +X); orijin farın açıklığının ortası. Işıklar aracın aynı bayraklarıyla gelir (`MF_LIGHT_HEAD`, `MF_LIGHT_DRL`, `MF_LIGHT_INDICATOR`). Komut satırından: `build/farcli <far.vfar | sablon:N | tohum:N> far.glb [kaporta]`.

**Henüz olmayan:** far şu an araca takılmıyor. Fabrika gövdelerinde far, gövde parçasının içinde; yeni bir farı oturtmak için gövdelerde far yuvası (kesik ve cep) gerekiyor. O gövdeler evdeki bilgisayarda Blender'da hazırlanıyordu ve bu depoda değil. Yuvalı gövdeler gelince far, `b.cutLines` ve `Bay_Headlamp_L` ile o yuvaya oturtulacak ve araç dosyası farın tarifini de taşıyacak. Eski Blender sürümü (`moduller_ornek/far_atolyesi/`) duruyor ama artık gerekmiyor.

## Boyutlar ve süreler

4 çekirdekli 2,3 GHz Xeon, tek iş parçacığı, bu depodaki sürüm:

| | Boyut |
|---|---|
| `.vveh` araç tarifi | **64–66 bayt** |
| `valtorre.vkit` ortak kütüphane | **13,8 MB** (9 gövde + 12 jant + 44 modül, her biri 4 LOD; oyunla bir kez gelir) |
| `.vmesh` pişmiş araç (Lucerna, LOD0) | 2,3 MB (kütüphaneyi kullanmak istemeyen motorlar için) |
| `.glb` (Lucerna, LOD0) | 17 MB (Blender'da incelemek için) |

| Gövde | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| Sferza | 782 bin, 37 ms | 335 bin, 26 ms | 148 bin, 12 ms | 82 bin, 8 ms |
| Gemma | 550 bin, 21 ms | 207 bin, 9 ms | 111 bin, 8 ms | 54 bin, 5 ms |
| Lucerna | 612 bin, 25 ms | 236 bin, 15 ms | 114 bin, 9 ms | 56 bin, 4 ms |
| Solenne | 696 bin, 25 ms | 277 bin, 14 ms | 121 bin, 10 ms | 58 bin, 7 ms |
| Strale | 556 bin, 18 ms | 203 bin, 10 ms | 113 bin, 6 ms | 58 bin, 5 ms |

Süre, kütüphane belleğe açıldıktan sonra aracın kurulması (çözme + bükme + boyama), fabrika hâlinde. Bölge sürgüleri kullanılınca alanın hesabı ve üçgen bölme eklenir: Gemma LOD0 bütün bölge sürgüleri 0,3'teyken ~270 ms, en uçtayken ~390 ms; LOD1'de 180–340 ms. Kütüphanenin açılması bir kez, ~50 ms. LOD2'den itibaren iç mekân, LOD3'te alt takım düşer.

550 araçlık bir garaj tarif olarak yaklaşık 36 KB tutar.

## Oyuna entegrasyon (Vulkan / C++)

`core/` klasöründeki 5 `.cpp` ve 5 başlık dosyasını, `third_party/meshoptimizer/` altındaki `vertexcodec.cpp` ve `indexcodec.cpp` ile birlikte projene ekle (C++17) ya da CMake ile `vehgen` kütüphanesini bağla.

```cpp
#include "vehgen.h"

// oyun açılırken bir kez
std::shared_ptr<vg::Kit> kit = vg::loadKitFile("valtorre.vkit");

vg::Spec spec;
vg::loadSpecFile("araclar/Valtorre Lucerna.vveh", spec);   // ~66 bayt

vg::GenOptions opt;
opt.lod = 0;                                   // 0 en detaylı ... 3 en hafif
vg::VehicleMesh car = vg::assemble(*kit, spec, opt);   // birkaç ms; iş parçacığında çalıştırılabilir

// Kolay yol: tek vertex/index tamponu, malzemeye göre alt parçalar
vg::Part all = vg::flatten(car);
//   all.verts   -> vg::Vertex { float pos[3], nrm[3], uv[2]; }  (32 bayt, VkBuffer'a doğrudan)
//                  uv[1] = bölge kimliği (vg::RegionId: burun, kaput, ... hasar bölgesi olarak kullanılabilir), uv[0] = 0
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

**`.vveh`** (sürüm 3): `"VVEH"`, sürüm, parametre sayısı, her parametre 1 bayt (gövde, 6 oran, jant, jant çapı, dışa açıklık, boya RGB, boya tipi, jant rengi, kaliper, krom süs, cam, döşeme, 22 bölge sürgüsü; bölge sürgülerinde 128 tam olarak fabrika), isim uzunluğu + isim (UTF-8), CRC-16. Sürüm 2 dosyaları açılır, bölge sürgüleri fabrikada kalır. İlk sürümün (formülle üretilen) dosyaları açılmaz.

**`.vkit`** (sürüm 2): gövde ve jant blokları; gövde başına yer işaretleri (bel çizgisi, teker yuvaları, ön ve arka camın alt ve üst kenarı, kaput ve bagaj yüksekliği, far ve stop merkezleri); her parça 16 bit konum + 16 bit oktahedral normal olarak kuantize, meshoptimizer'ın vertex/index kodlayıcısıyla sıkıştırılmış, 4 LOD. Ayrıntı: `core/vk_format.h`.

**`.vfar`** (sürüm 1): `"VFAR"`, sürüm, şekil ailesi, ailenin sürgüleri (kimlik + değer), ölçek, kıvrılma, kavis, derinlik, baskı, kasa rengi, LED rengi, tohum, serbest çizim noktaları, iç parça grupları, isim, CRC-16. 100–250 bayt.

**`.vmesh`**: tek araç, kuantize ve sıkıştırılmış hazır mesh; okuyucu `vg::loadVMesh()`.

## Kütüphaneyi yeniden kurmak

`tools/kitbuild.cpp` Blender'dan çıkan glTF araçları okur, parçalara ayırır, LOD'ları meshoptimizer ile üretir ve `valtorre.vkit` yazar. Kaynak `.blend` / `.glb` dosyaları bu depoda değil (araba başına 15–23 MB). Yeni bir gövde eklemek için aynı isimlendirmeyle (Body_Shell, Pivot_Door_F_L, WFL / WFL_Tyre / WFL_Rim / WFL_Brake, SKT_...) dışa aktarılmış bir glb yeterli.

```
build/kitbuild <araba_tasarim klasörü> valtorre.vkit
build/isect_kit valtorre.vkit [gövde#] [--visible]
build/normcheck valtorre.vkit [gövde#]
build/sweep valtorre.vkit [rastgele ayar sayısı] [lod] [tohum] [--csv sonuc.csv]
build/audit valtorre.vkit [gövde#] [--lod n] [--csv sonuc.csv]
```

## Derleme

```
# Windows (Visual Studio 2022 veya MinGW) / Linux
cmake -B build
cmake --build build --config Release
# Linux'tan Windows exe'si
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw.cmake && cmake --build build-win
```

Kökteki `AracStudyosu.exe`, MinGW ile statik derlenmiş sürümdür (yalnızca Windows'un kendi DLL'lerini kullanır). `.github/workflows/build.yml` her push'ta Windows (MSVC) ve Linux derlemesini yapar, exe'yi Türkçe karakterli bir klasörde yazılımsal OpenGL ile açar; Linux'ta kesişme, normal ve tarama testini (her gövde için 51 ayar, LOD2) çalıştırır ve denetimin listesini yazdırır.

## Şu anki durum (dürüst)

Hazır olanlar:
- Prosedürel üretilen 9 gövde (sedan, fastback, GT, süper spor, hatchback, SUV, arazi); kapılar, kaput ve bagaj/bagaj kapağı menteşe ekseniyle açılıyor, açılan kapağın altında kapalı motor bölmesi ve bagaj havuzu var.
- 12 bölge, 22 bölge sürgüsü; araca tıklayınca bölge seçimi. Tarama testi her gövdede tek tek ve birlikte en uç ayarlarda katlanma, açılma ve yeni kesişme arıyor (`build/sweep valtorre.vkit 20`): 801 durumda 41 hata. Gövde sacında katlanma, açılma veya tekerlek çakışması yok; hataların 37'si far/stop/ızgara modüllerinin kendi katmanları arasında (lamba gövdesinde tek bir üçgende en çok 3 mm katlanma, lens ile yuva arasında birkaç cm²), 4'ü Gemma'da tavan en kavisli ayardayken tavan spoylerinin kaba üçgenlerinin tavana değmesi.
- Oran değişikliği parçaları birbirine sokmuyor; jant değişimi kaliperle çakışmıyor (ölçüm yukarıda).
- 4 LOD, her biri hazır; kurulum milisaniyeler.
- Far atölyesi stüdyonun içinde: gerçek ölçülü şablonlar, şekil sürgüleri, serbest çizim, iç parça grupları; 546 farlık testte 0 kesişme.

Henüz AAA seviyesinde olmayanlar:
- Gövdeler 9 modelden biri olmak zorunda; iki gövdenin önünü ve arkasını birleştirmek gibi parça karıştırma yok. Oranlar ±%8–15, bölge sürgüleri gövdeye göre 3–33 cm aralığında; daha büyük değişiklik, gerilme sınırını aşıp yüzeyleri katlayabileceği için kapalı.
- Fabrika modellerinde titreyen üst üste katmanların %43'ü kütüphane kurulurken ayrılıyor; kalan, birbirine kaynaklı kapı kenarı parçaları. Çıtaların boyaya açıyla girdiği çizgiler (her gövdede 280–450 nokta) olduğu gibi duruyor; görüntüde temiz, ama sıfırlanması Blender'da elle düzeltme ister.
- İç mekân sade: koltuklar, torpido, gösterge, orta ekran, konsol, direksiyon ve tavan döşemesi var ama basit formlarda. Motor bölmesi motorsuz, koyu bir havuz.
- Doku (texture) yok; Sferza'daki dikiş, ekran ve ızgara ağı dokuları kütüphanede ortalama renge indirgendi. Kir, hasar, çıkartma yok.
- Far atölyesindeki farlar henüz araca takılmıyor (yuvalı gövdeler gerekiyor, yukarıda). Modern far şablonlarının ölçüleri tahmini.
- Önizlemede ekran-uzayı gölge (AO) yok; asıl görüntü senin motorunun ışıklandırmasına bağlı.
- Windows exe'si GitHub CI'da yazılımsal OpenGL ile açılıp kaydetme/fotoğraf testinden geçti; gerçek bir ekran kartında bizzat denenmedi.

## Lisanslar

Üçüncü parti: Dear ImGui (MIT), GLFW (zlib), meshoptimizer (MIT), cgltf (MIT), stb_image / stb_image_write (MIT / kamu malı), Barlow yazı tipi (SIL OFL 1.1), Khronos başlıkları (MIT). Lisans metinleri `third_party/` altında.
