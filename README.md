# Valtorre Araç Stüdyosu

## Elle çizilen arabalar

![Falena, otuzların akıcı kupesi](docs/qa/falena/on.jpg)

![Sparviero, D segmentinin spor sedanı](docs/qa/sparviero/on.jpg)

![Bracco, doksanların hızlı station wagon'u](docs/qa/bracco/on.jpg)

![Pettirosso, oyunun ilk arabası](docs/qa/pettirosso/on.jpg)

![Cetonia, ortadan motorlu hiper spor](docs/qa/cetonia/on.jpg)

![Levriero, uzun kaputlu V12 GT](docs/qa/levriero/on.jpg)

| | | |
|---|---|---|
| ![Albanella, spor sedan](docs/qa/elle/albanella/on.jpg) | ![Razza, ortadan motorlu süper spor](docs/qa/elle/razza/on.jpg) | ![Istrice, hızlı küçük araba](docs/qa/elle/istrice/on.jpg) |
| ![Muflone, aile SUV'u](docs/qa/elle/muflone/on.jpg) | ![Stambecco, köşeli arazi aracı](docs/qa/elle/stambecco/on.jpg) | ![Renna, kamyonet](docs/qa/elle/renna/on.jpg) |
| ![Damigella, roadster](docs/qa/elle/damigella/on.jpg) | ![Montone, muscle car](docs/qa/elle/montone/on.jpg) | ![Camoscio, shooting brake](docs/qa/elle/camoscio/on.jpg) |
| ![Pellicano, aile aracı](docs/qa/elle/pellicano/on.jpg) | ![Gheppio, arkadan motorlu spor](docs/qa/elle/gheppio/on.jpg) | ![Garzetta, altmışların GT'si](docs/qa/elle/garzetta/on.jpg) |
| ![Tasso, seksenlerin ralli arabası](docs/qa/elle/tasso/on.jpg) | ![Martora, elektrikli crossover](docs/qa/elle/martora/on.jpg) | ![Cigno, uzun lüks sedan](docs/qa/elle/cigno/on.jpg) |
| ![Ghiro, şehir arabası](docs/qa/elle/ghiro/on.jpg) | | |

Her biri yüzey yüzey çizildi: gövdesi, camları, lambaları, jantları, kabini ve motor bölmesi yalnız ona ait. Tarifleri 126-131 bayt (`presets/ADI.vveh`); stüdyo en yeni araba Falena ile açılır, ötekiler **Gövde** sekmesinin başında kart olarak durur. [Bütün arabalar, kabinleri, sınamalar ve zayıf kalan yerler](docs/qa/elle/README.md) · [Levriero'nun raporu](docs/qa/levriero/README.md) · [Cetonia'nın raporu](docs/qa/cetonia/README.md) · [Pettirosso'nun raporu](docs/qa/pettirosso/README.md) · [Bracco'nun raporu](docs/qa/bracco/README.md) · [Sparviero'nun raporu](docs/qa/sparviero/README.md) · [Falena'nın raporu](docs/qa/falena/README.md).

Oyunda kurmak için: `Spec s; vg::handSpec(no, s); auto araba = vg::assemble(kit, s, secenek);`. `no` 1'den `handCount() - 1`'e kadar gider, `handNames()` adları, `handKind(no)` tipi verir. Yeni çekirdek gerekir; eski çekirdek bu tarifleri sıradan bir gövde olarak açar. Çizimler `tools/yuzeyler/ADI.txt`; değiştirdikten sonra `python3 tools/cizim_gom.py` çalıştırılır.

## Gerçek ışık

![Eski hızlı görüntü, yeni hızlı görüntü, gerçek ışık](docs/qa/cetonia/isik.jpg)

Alttaki **Gerçek ışık** düğmesi resmi ışın ışın hesaplar: araba kendini ve yolu yansıtır, cam ışığı büker, fotoğraf da böyle çekilir. Hızlı görüntü ve oyun aynı bilgiyi köşe başına 4 bayt olarak kullanır; Vulkan örneği hazır. [Oyuna bağlama ve yeni malzemeler](docs/isik.md).

## Yaşanmışlık

![Aynı araba: tertemiz, kullanılmış, tozlu](docs/qa/bracco/yasanmislik.jpg)

Alttaki **Yaşanmışlık** kaydırıcısı her arabayı kullanılmış gösterir: toz, teker arkasında yol çamuru, jantta fren tozu, burunda taş izi, vernikte yıkama çiziği; cam yalnız sileceğin değdiği yerde temizdir. Oyunda köşe başına 4 bayt ve her karede dört sayı ister. [Oyuna bağlama](docs/yasanmislik.md).

![Kalınlığı olan çamur](docs/qa/sparviero/camur.jpg)

Yanındaki **Çamur** kaydırıcısı kalınlığı olan bir kabuk serer: tekerin savurduğu yerde kabarır, uzaklaştıkça damlalara dağılır, kapıyla açılır, tekerle döner, çarpmada sacla bükülür. Oyunda tek çağrı: `vg::layMud(mesh, secenek)`.

## Ezilme ve parçalanma

![Aynı modül, farklı çarpmalar](docs/qa/ezilme/arabalar.jpg)

Modüldeki her araba çarpınca ezilir: sac katlanır, boya sıyrılır, camlar çatlar. Her parça kendi biçiminde kırılır (far çatlar, camı dökülür, yuvasına gömülür, kablosuyla sarkıp sallanır ya da kopar; tampon köşesinden açılır, yerde sürünür, bölünür), altından gerçek arabadaki gibi köpük, tampon demiri, radyatör, kablolar ve kaynaklı sac çıkar ve aynı tür çarpma her arabada başka türlü biter. Tarif dosyaları değişmedi. Stüdyoda sağ paneldeki **Çarpma denemesi** ile dene. [Oyuna bağlama, bedeli, sınama ve zayıf yerler](docs/ezilme.md)

## Sürüş

![Araba işbaşında](docs/qa/simulasyon/hareket.jpg)

Her arabanın bütün sürüş verisi (motor, vites, süspansiyon, lastik, fren, hava, kütle), hareket eden parçaları (direksiyon, ibreler, pedallar, silecekler, salıncaklar, yaylar, akslar) ve motordan bağımsız bir sürüş çözücüsü var; kazadan sonra da hasarlı hâliyle sürülür. Stüdyoda sağ paneldeki **Sürüş** ile dene. [Oyuna bağlama, arabaların değerleri, bedeli ve zayıf yerler](docs/surus.md)

## Diğer 26 tasarım

**Gövde → Yeni tasarım** bölümünde 26 tasarım kart olarak duruyor. Birine tıklayın ya da **Rastgele araç üret** düğmesine basın: her tasarım gövdesi, farı, ızgarası, tamponları, stopu ve kabiniyle bir bütün olarak çizildi; rastgelelik yalnızca birbirine uyan seçenekler, renkler ve küçük ölçü farkları arasında seçiyor. **Sürücü** düğmesi kamerayı sürücünün gözüne koyar, fareyle etrafa bakılır. Stüdyo araçla birlikte güneşli bir dağ yolunda açılıyor; stüdyo, açık hava ve gece ışığı alttaki düğmelerde.

![Stüdyonun açılışı: araç taranmış gerçek bir yolda](docs/img/studyo.jpg)

![Art arda 24 rastgele araç, seçilmeden](docs/qa/cizilmis-araclar/rastgele-24-on.jpg)

![Aynı araçların sürücü koltuğundan görünüşü](docs/qa/cizilmis-araclar/surucu-24.jpg)

[Bu sürümün görselleri, önce/sonra, ölçümler ve hâlâ eksik olanlar](docs/qa/cizilmis-araclar/README.md) · [Önceki sürümlerin raporu ve Vulkan ölçümleri](docs/qa/README.md)

**Elle çizilen araçlar:** bir araç artık tablolardan seçilmek yerine bir sayfa metinle çizilebilir: gövde çizgileri, ızgara, tamponlar, far, stop, jant, arma ve üstüne takılan parçalar (ek far, kanat, panjur, bavul, ip...). `vg::readDrawing(metin, spec, &hata)` çizimi tarife ekler, `vg::assemble` ona göre kurar. Metinde yazmayan her şey tarifin sayılarından gelir. Komutların listesi [core/vk_drawing.cpp](core/vk_drawing.cpp) ve [core/vk_extras.cpp](core/vk_extras.cpp) başında. Stüdyoyla gelen 26 tasarım da böyle metinlerdir ([tools/cizimler](tools/cizimler), `python3 tools/cizim_gom.py` ile çekirdeğe girer); tarif onları numarasıyla taşır. Kendi yazdığınız çizim `.vveh` dosyasına kaydedilmez, oyun kendi metnini taşır.

Vulkan / C++ oyunları için araç tasarım platformu. Kullanıcı birkaç tıkla araç tasarlar; oyuna giden araç dosyası **yaklaşık 135 bayt** olur (kendi çizdiği far varsa 100–250 bayt daha). Oyun aracı yükleme anında, oyunla bir kez gelen ortak parça kütüphanesinden (`valtorre.vkit`, 14,6 MB) kurar.

![26 tasarım: Kasırga, Lodos, Karayel, Alaca, Kuzgun, Boran, Martı, Yağız, Doruk, Kervan, Sezgi, İnci, Şimşek, Poyraz, Meridyen, Zarif, Meltem, Kudret, Akıncı, Kırlangıç, Göçebe, Yayla, Dağcı, Yıldırım, Ada, Kardelen](docs/img/siniflar.jpg)

![26 tasarım önden](docs/img/siniflar_on.jpg)

![26 tasarım arkadan](docs/img/siniflar_arka.jpg)

![13 yan yüzey biçimi, aynı gövdede](docs/img/yan_yuzeyler.jpg)

![15 ön tampon: her biri saca preslenmiş kendi kıvrımları, cepleri ve hava kanallarıyla](docs/img/tamponlar.png)

![9 kabin düzeni: lüks, spor, sürücü odaklı, dik, klasik, hiper, panoramik, kokpit, arazi](docs/img/ic_mekanlar.png)

![12 yeni jant: çelik, telli, klasik beş kol, örgü, türbin, dövme, arazi...](docs/img/jantlar.png)

![Açık hava, stüdyo ve gece ışığında yakın plan](docs/img/ortamlar.png)

![Parçalanma: tampon, çamurluk, kapı, far ve camlar ayrı parça](docs/img/parcalar.png)

![İlk 12 sınıfın motor bölmeleri: sıralı 4 ve 6, V6, V8, V12, boksör](docs/img/motorlar.png)

![9 fabrika gövdesi](docs/img/yeni_govdeler.png)

![9 fabrika gövdesi arkadan: hatchback ve SUV'larda tek parça bagaj kapağı](docs/img/govdeler_arka.png)

![Editör: araca tıklanan bölge turuncu yanar, sürgüleri solda açılır](docs/img/editor_bolgeler.png)

![Lucerna: fabrika, bölge sürgüleriyle alçak ve yatık, dik ve yüksek](docs/img/bolge_ornek.png)

![Oranlar: aynı Ruvera kısa, fabrika ve uzun](docs/img/oranlar.png)

![Yakın plan: far, ayna, ön cam, çamurluk (Solenne)](docs/img/yakin_plan.png)

## Hemen aç (Windows, tek tık)

1. GitHub'da **Code → Download ZIP** ile indir ve bir klasöre aç.
2. **`AracStudyosu.exe`** dosyasına çift tıkla. `valtorre.vkit` aynı klasörde durmalı. Kurulum yok, DLL yok, internet gerekmez.
3. İmzasız bir exe olduğu için Windows "bilgisayarınız korundu" diyebilir: **Ek bilgi → Yine de çalıştır**.

Gereken tek şey OpenGL 3.3 destekleyen bir ekran kartı. Kaydedilen araçlar exe'nin yanındaki `araclar/` klasörüne gider; Türkçe karakterli klasör yollarında da çalışır.

Eski bir `.vmesh` dosyasına süspansiyon bağlantılarını, ekran konumlarını ve elektrikli araç bilgisini eklemek için araç tarifini (`.vveh`) bu sürümde açıp **Pişmiş mesh** düğmesiyle yeniden dışa aktarın. [Önce ve sonra görüntüleri ile 18 aracın test sonuçları](docs/qa/README.md#ghironun-süspansiyonu-ve-vmesh-dosyasından-yükleme)

## Sürüm 2: neden temel değişti

İlk sürüm her parçayı (gövde, cam, far, ayna, iç mekân) ayrı bir formülden, birbirinden habersiz üretiyordu. Ölçünce her arabada 14–23 bin üçgen çiftinin birbirinin içinden geçtiği çıktı; örneğin iç mekân arka jantların, cam çıtaları kaportanın içindeydi. 96 baytlık saf formülle hem temiz birleşen hem de AAA görünen bir gövde çıkmıyordu.

Sürüm 2'de araçlar formülle üretilmiyor:

- **Gövdeler kendi üreticimizden:** 9 gövde `tools/blender_gen/` ile analitik, tek parça bir yüzeyden üretiliyor. Oranlar gerçek araçlardan ölçülen sınırlar içinde kendini düzelten bir çözücüden geçiyor; cam, kapı, kaput ve bagaj çizgileri kısıtlı üçgenlemeyle düzgün eğriler; paneller 10 mm sac kalınlığında, kenarları kapalı ve her panel boşluğunun arkasında bir iç flanş var, aralıktan kabin görünmez; gölgelendirme normalleri üçgenlerden değil yüzey fonksiyonundan geliyor; hatchback ve SUV'larda bagaj kapağı camla birlikte arka yüzden tampona kadar iner; iç mekân dolu. Yöntem ve oran tablosu: [docs/oranlar.md](docs/oranlar.md). Gövde, cam, kapılar, kaput, bagaj, kokpit, alt takım, lastik ve fren ayrı parçalar; far, ızgara ve modüllerle birlikte araba başına 445–566 bin üçgen (LOD0).
- **Oranlar tek bir bükmeyle değişir:** ön/arka çıkıntı, dingil mesafesi, genişlik, tavan yüksekliği ve yerden yükseklik bütün araca aynı anda uygulanan, her eksende sürekli artan (tersinir) bir bükmeyle değişir. Böyle bir bükme, birbirine değmeyen iki yüzeyi birbirine değdiremez. Tekerleklerin çevresinde bükmenin eğimi 1 olduğu için teker yuvaları tam yuvarlak kalır.
- **Jantlar kütüphaneden:** 9 aracın jantı ve 3 mod jant her gövdeye takılabilir; jant o aracın lastiğine ve frenine göre ölçeklenir, kaliperin içine girecekse kol yüzü dışa çekilir.
- **Renkler:** boya (5 tip), jant, kaliper, krom süsler, cam koyuluğu, döşeme.
- **Kapılarda** gövdeyle aynı yüzeyden çıkan gömme kapı kolu, **aynalar** ön yan camın köşesinde, kapıya bağlı (`core/vk_mirror.*`, araca göre üretilen 6 tasarım).

## Sürüm 4: gövde çalışma anında tariften üretiliyor

Gövde artık hazır bir modeli bükerek değil, C++ üreticisiyle (`core/vk_bsurf`, `vk_bodymesh`, `vk_bodyaux`, `vk_bodygen`) tariften baştan kuruluyor. 9 Valtorre bu üreticinin hazır tarifleri. Yeni olanlar:

- **11 gövde tarzı:** sedan, fastback, kupe / GT, ortadan motorlu, hatchback, SUV, arazi, arkadan motorlu, station, minibüs, pikap; hepsi her tabana uygulanabilir, 2 ya da 4 kapı.
- **Karakter sürgüleri:** köşelilik, ön ve arka çamurluk kası, tavan çizgisi, cam altı çizgisi, bagaj boyu, burun ve kuyruğun üstten kavisi, lastik çapı ve genişliği; çamurluk kasının yayılımı ve ağız dudağı, arka sütun kalınlığı, yan camın arka dönüşü, burun alçalması, çene, **kaput ucu keskinliği** (kaputun yumuşakça buruna dönmesinden net kenara; far ve ızgara kaput çizgisinin hemen altına kendiliğinden yerleşir ve o çizgiyle birlikte eğilir).
- **Stoplar araca göre üretiliyor** (`core/vk_taillamp.*`, 12 tasarım): kuyruğun yüzeyine oturur, bagaj aralığında ikiye bölünür, kapakla birlikte açılır ve kopar.
- **Bagaj kapağı** sedan, fastback ve GT'de kuyruk kenarını aşıp tampona iner.
- **Ölçüyle kur:** Oranlar sekmesine uzunluk, genişlik, yükseklik, dingil ve lastik çapını santimle yaz; sürgüler o ölçüye oturur (`vg::fitDimensions`).
- **Motor bölmesi** (`core/vk_engine.*`): sıralı 4 / 6, V6, V8, V12 ve boksör motor; sınıfa göre kendiliğinden seçilir ya da elle değişir. Ortadan ve arkadan motorluda arkada durur.
- **Küçük dış parçalar** (`core/vk_trim.*`): cam çıtaları (siyah, krom, gövde rengi), silecekler, depo kapağı, armalar, model yazısı, tavan şeritleri, anten. Üstünde durdukları panele bağlıdır; panel açılınca ya da kopunca onunla gider.
- **Preslenmiş sac** (`core/vk_sculpt.*`): kıvrım, cep, kaburga ve hava kanalları kapıya, çamurluğa ve tampona gerçekten basılır; dış sac, kıvrılmış kenar ve iç sac birlikte gider, kapı döşemesi de onu izler. Üçgenler yalnızca biçimin gerektirdiği yerde sıklaşır: düz bir kıvrım boyunca uzun kalırlar.
- **Yan yüzey** (`side_form`, 9 biçim) ve derinliği (`side_depth`): düz, keskin hat, kama, içbükey, çift hat, basamaklı panel, ayrı çamurluk, arazi kaburgası, hava kanalı.
- **Burun biçimi** (`nose_form`, 7 seçenek): gövdenin kendi burnu, gaga, köpekbalığı, ok, küt, yuvarlak, alçak ve geniş. Burun yüzeyinin kendisini değiştirir, yalnızca far ve ızgarayı değil.
- **Kabin** (`cabin`, 10 seçenek): torpido, gösterge, direksiyon, orta konsol, vites, cam kolu ve malzemeler düzene göre değişir; 0 gövdeye uygun olanı seçer.
- **Dik kabinli araçlarda** (arazi, minibüs, wagon) ön direkler tavandan kaputa düz iner; ön cam dipte dışa bükülmez.
- **Tampon işçiliği ve kaput çizgisi:** iki sürgü, tamponun raf ve köşe ceplerini, kaputun iki yanındaki keskin çizgiyi düzden belirgine götürür.
- **Eklentiler:** marşpiyel (5 tür), çamurluk ağzı kaplaması (3), yan çıta (3), çamurluk ızgarası (3), tavan rayı / sepeti, bagaj kapağında stepne. Hepsi oturduğu panelle birlikte kopar.
- **12 yeni jant** (`core/vk_wheel.*`) koddan üretiliyor; kütüphanedeki 12 jantla birlikte 24.
- **Düz burunlu araçlarda çamurluk derzi** farın altından dik iner; önceden saca eğik girip çatlak gibi açılıyordu.
- **Ezik sac denetimi** (`tools/dent.h`): `classtest` ve `gensweep` her araçta boyalı sacın çökük bir yeri olup olmadığına bakar.
- **Aynı tarif, aynı araç:** Oyun arabayı değil tarifini taşır, bu yüzden üretim her çalıştırmada bit bit aynı sonucu verir. `tools/reptest` aynı tarifleri karışık sırada, aynı anda ve önbellekli / önbelleksiz kurup karşılaştırır.
- **İki renk boya:** cam altı çizgisinin üstü ikinci renk.

`tools/classtest.cpp` 26 araç sınıfını yalnızca dış ölçülerinden kurar ve sonucu ölçer: hepsinde sapma 1,5 cm ya da daha az. Ölçüler genel bilgiden yazıldı, üretici kataloğundan doğrulanmadı; hiçbir gerçek aracın geometrisi kullanılmadı. `classtest valtorre.vkit klasör` bu 26 tarifi `.vveh` olarak yazar, editörde açılır.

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

**Neden bozulmuyor:** Bütün sürgüler aracın tamamına uygulanan tek bir yumuşak kaydırma alanına katkı verir. Boya, cam, çıtalar, farlar, aynalar, kapılar ve iç mekân aynı alanla hareket eder; ayna kapısından, cam çıtası camdan ayrılmaz. Alanın her noktadaki gerilmesi 1'in altında tutulduğu sürece, birbirine değmeyen iki yüzey birbirinin içine giremez ve hiçbir yüzey kendi üstüne katlanamaz (matematiksel olarak: p → p + d(p) eşlemesi bire bir olur). Her gövde açılırken her sürgünün o gövdedeki gerilmesi bir ızgarada ölçülür; sürgünün menzili bu ölçüme göre belirlenir (tek başına en fazla 0,55). Birkaç sürgü aynı yeri birlikte gererse toplam 0,76'yı geçmesin diye hepsi birlikte kısılır ve editör bunu yazar. Lastiklerin çevresinde alan sıfıra iner: teker yuvaları ve tekerlekler yerinde kalır.

**Düz üçgen sorunu:** Kaydırma alanı kavisli, modelin üçgenleri düz. Büyük bir üçgen yalnızca köşelerinden taşınırsa kavisi kesip geçer. `vg::assemble` her kenarın ortasında ve çeyreklerinde alanın kavisini ölçer ve kavisten 0,1 mm'den (LOD0; LOD1 ve üstünde 0,2 mm) fazla sapan kenarları böler. 25 cm'den uzun kenarlar her durumda bölünür (büyük düz paneller ancak böyle kavise uyar). Karar yalnızca kenarın iki ucuna bağlı olduğu için komşu üçgenler ve komşu parçaların ortak kenarları aynı şekilde bölünür, çatlak açılmaz (açık kenarların toplam uzunluğu ölçülerek doğrulandı). Fabrika hâlinde hiçbir şey bölünmez; Gemma LOD0'da bütün bölge sürgüleri 0,3'teyken üçgen sayısı %15, en uçtayken %45 artar.

## Tarama testi

`tools/sweep.cpp` her gövdeyi 69 ayarla kurar ve fabrika aracıyla üçgen üçgen karşılaştırır: her bölge sürgüsü tek başına −1 ve +1'de, bütün bölge sürgüleri birlikte +1 ve −1'de, bütün sürgüler (oranlar ve jant dahil) en üstte, en altta ve dönüşümlü, ayrıca istenen sayıda rastgele ayar (yarısı rastgele köşeler). Hata sayılanlar:

- **Katlanma:** fabrikada en az 0,5 mm eninde olup yönü 0,2 mm'den fazla dönen üçgen.
- **Esneme:** kenarı 3 katından uzun ya da 0,3 katından kısa olan üçgen.
- **Açılma:** fabrikada aynı noktada duran iki köşenin (ek yeri, camın contası) 0,5 mm'den fazla ayrılması.
- **Yeni kesişme:** iki parçanın fabrikada kesişmedikleri bir yerde birbirinin içinden geçmesi; 1 cm'lik hücrelerle, fabrika gövdesi üzerindeki yerine göre karşılaştırılır. Bir parça çifti için 3 hücre ve üstü hata.
- **Yer:** gövdenin yere 2 cm'den fazla yaklaşması.

Modelin kendisinde 1 mm'den yakın üst üste duran yüzeyler (ör. kapı sacı ile iç kaplama) her türlü bükmede hangisinin önde kalacağını değiştirir; bunlar ayrı sayılır ve modelin kendi hatası olarak denetimde listelenir.

Sonuç (LOD1, 6 rastgele ayarla gövde başına 75 durum):

| Gövde | Durum | Hata | En kötü kenar oranı | En büyük ek yeri açılması | Yeni kesişme |
|---|---|---|---|---|---|
| Sferza | 75 | 0 | 2,13x | 0,062 mm | 0 cm² |
| Gemma | 75 | 0 | 2,08x | 0,053 mm | 0 cm² |
| Ondina | 75 | 0 | 2,24x | 0,074 mm | 0 cm² |
| Lucerna | 75 | 0 | 2,13x | 0,082 mm | 0 cm² |
| Solenne | 75 | 0 | 2,03x | 0,062 mm | 0 cm² |
| Sovrana | 75 | 0 | 2,15x | 0,068 mm | 0 cm² |
| Rocca | 75 | 0 | 2,23x | 0,069 mm | 0 cm² |
| Corteo | 75 | 0 | 2,26x | 0,069 mm | 0 cm² |
| Ruvera | 75 | 0 | 2,10x | 0,073 mm | 0 cm² |

En kötü kenar oranı, bir kenarın fabrikadaki boyuna göre en çok ne kadar uzadığı ya da kısaldığı; sınır 3x ve 0,3x. CI aynı testi LOD2'de 2 rastgele ayarla her gönderimde koşuyor (639 durum, 0 hata).

Bu sonuca giden düzeltmeler:

- **Büyük düz paneller:** Taban halısı gibi 2 metrelik tek üçgenler, sürgü yalnızca bir köşesini oynattığında eğilip yakınındaki konsolun içinden geçiyordu. Uyarlamalı inceltme bir kenarı ikiye bölünce karşı köşeye yeni uzun kenarlar doğduğu için bu panellerde hiç yakınsamıyordu. Artık 25 cm'den uzun her kenar bölünüyor, ardından eğrilik testi devam ediyor.
- **Tekerleğe giren halı:** Taban halısı teker davlumbazlarının yanında içeri basamaklanır; lastiğe yanda 6,5 cm, önde ve arkada 7,5 cm pay bırakır (bütün sürgüler en alttayken bile değmesin diye). Arkada, kuyruğa doğru yükselen alt sacla birlikte yükselir, alt sacın altına taşmaz. Davlumbaz yanındaki aralıktan görünen alt sacın üst yüzü de halı kaplıdır.

## Fabrika gövdelerinin denetimi

`tools/audit.cpp` her gövdeyi fabrika hâlinde kurar ve iki tür hatayı ölçer; `tools/isect_kit.cpp` aynı aracı oranlar en uçtayken ve 12 jantın her biriyle kurar. Bütün tablolar ve yöntem: [docs/olcum.md](docs/olcum.md).

- **Kesişme çizgileri:** 160 yönden dışarıdan görünen kesişme kümesi gövde başına 7–38. Hepsi bir parçanın ötekine bilerek gömüldüğü yerler (koltuk dikişi, stop camının içindeki şerit ve LED'ler, ayna kapağındaki sinyal, tampon kromu ile ızgara tabanı). Gövde sacının başka bir parçaya girdiği küme yok.
- **Titreyen katmanlar** (`--zfight`): iki malzemenin yarım milimetreden yakın üst üste durduğu görünen alan, görünüm başına 59–73 cm². Yarısına yakını panel boşluğunun kenarı (boşluğun duvarı ile boya, çizgi kalınlığında), kalanın çoğu koltuk dikişleri. Plaka bandı ve çıtalar gibi ayrı duran ince parçaları `kitbuild` 1 mm kaydırıyor.
- **İç içe geçme:** lastik ile gövde ve jant ile kaliper arasında hiçbir ayarda kesişme yok (9 gövde × 12 jant). Oranları en uca çekmek 8 gövdede hiçbir yeni parça çiftini değdirmiyor; Ruvera'de oranlar en üstteyken stop lambasının içindeki şerit kırmızı camına değiyor (4 nokta, camın arkasında).

Önceki sürümün belgelerinde yazan "dışarıdan görünen gövde–gövde kesişme 0" ölçülmemişti; `kontrol.sh` o zaman `isect_kit`'i `--visible` ile çalıştırmıyordu. Şimdiki sayılar gerçek ölçümdür.

## Ön cam ve sütun birleşimleri

Sütun, ön cam ve kapı üstü birleşimlerinde görülen tırtıkların iki nedeni vardı, ikisi de düzeltildi:

- **Yüzey normalleri:** Blender modellerinde kalın camların ve kıvrık panel kenarlarının kenar köşeleri, yüzle kenardaki ince duvar arasında paylaşılıyordu. Bu köşelerin normali 30–50 derece duvara doğru eğikti; yansımalar büyük üçgenleri diş diş gösteriyordu. `tools/kitbuild.cpp` artık normalleri yüzlerden yeniden hesaplıyor (camda 30, diğer malzemelerde 45 derecelik kırılma açısıyla); açının üstünde ayrılan köşe ayrı tepe noktası alıyor. Şekil değişmiyor, yalnızca gölgelendirme.
- **Önizlemede cam sırası:** Üst üste binen camlar (sütun camının altındaki kapı camı, kalın camın iki yüzü) üçgen sırasıyla karıştırılıyordu; sonuç üçgenden üçgene değişiyordu. Editör ve Vulkan örneği artık önce camın derinliğini yazıp yalnızca en öndeki cam katmanını boyuyor. Kendi motorunda camı sıralı çizmiyorsan aynısını yapmanı öneririm.

`tools/normcheck.cpp` her gövdeyi fabrika hâlinde ve bütün oranlar en uçtayken, 4 LOD'da kurar ve boya, cam ve süslerde normali kendi üçgeninden 25 dereceden fazla sapan köşeleri sayar. Normaller artık analitik yüzeyden geldiği için LOD0'da bu oran %0,05–0,24; tablo [docs/olcum.md](docs/olcum.md) içinde.

![Sütun ve kapı üstü birleşimi: önce ve şimdi](docs/img/sutun_once_sonra.png)

![Aynı birleşim bütün oranlar en büyük ve en küçükken](docs/img/sutun_uc_ayarlar.png)

## Editör

| Sekme | Ne yapar |
|---|---|
| **Gövde** | 9 Valtorre: Sferza, Gemma, Ondina, Lucerna, Solenne, Sovrana, Rocca, Corteo, Ruvera; gövde tarzı, kapı sayısı; rastgele araç |
| **Parçalar** | Far (17 şablon ya da atölyede çizilen far), 26 ızgara, ön ve arka tampon, stop, kaput, spoyler, ayna; far ve ızgaranın boyu, yüksekliği, açıklığı, eğimi |
| **Bölgeler** | Araca tıkla: o bölge turuncu yanar, sürgüleri açılır. 12 bölge, her birinin kendi sürgüleri; "bu bölgeyi fabrika hâline döndür" |
| **Oranlar** | "Hızlı oran" düğmeleri (Sportiflik, Boy, Arazi duruşu, Kabin) ve ön çıkıntı, dingil, arka çıkıntı, genişlik, tavan, yerden yükseklik sürgüleri; karakter sürgüleri; santimle "Ölçüyle kur" |
| **Tekerlek** | 12 jant (görselli), jant çapı (lastik dış çapı aynı kalır), dışa açıklık, jant ve kaliper rengi |
| **Renk** | İtalyan paleti + özel renk, iki renk boya, boya tipi, krom süsler, cam koyuluğu, döşeme |
| **Tümü** | Bütün ayarlar |
| **Far** | Far atölyesi: gerçek ölçülü şablonlar, şekil ve serbest çizim, iç parçalar (aşağıda) |

Alt çubuk: Stüdyo / Açık hava / Gece / Yol ışığı (Yol: taranmış gerçek bir pist ve onun ışığı), farlar, fren lambası, kapı-kaput-bagaj açma, döndürme, kamera açıları, 1920×1080 fotoğraf. Fare: araca tek tık bölge seçer, sol tuşla sürükle döndür, sağ tuş yükseklik, tekerlek yakınlaştır, çift tık sıfırla. Sürgü oynarken önizleme LOD2'de, bırakınca LOD0'da kurulur. `Ctrl+Z` / `Ctrl+Y` geri al / yinele, `Ctrl+S` kaydet.

## Far atölyesi (oyunun içinde, Blender'sız)

![Far atölyesi: solda gerçek ölçülü çizim (10 mm ızgara) ve şekil sürgüleri, ortada aynı farın 3B hali](docs/img/far_atolyesi.png)

Stüdyonun **Far** sekmesi. Far Blender'da değil, platformun kendi C++ çekirdeğinde (`core/vk_lamp.*`) kuruluyor; oyun da aynı kodu kullanıyor. Oyuna giden şey farın tarifi: **`.vfar`, 100–250 bayt**. Oyun yüklerken bu tariften camı, kasayı, iç parçaları ve kaportaya açılacak yuvayı kendisi kurar (bir far 40–500 ms).

**Gerçek ölçüden başla.** Atölyede 17 hazır şablon var.

| Şablon | Ön yüz | Kaynak |
|---|---|---|
| Yuvarlak 7 inç | 178 mm çap | SAE standart sealed-beam |
| Dörtlü yuvarlak 5¾ inç | 146 mm çap, iki far | SAE standart sealed-beam |
| Dikdörtgen | 200 × 142 mm | SAE J1132 (1976) |
| Dörtlü dikdörtgen | 165 × 100 mm, iki far | SAE standart sealed-beam |
| Hiper kama, Uzun GT, Cam kapaklı klasik, C çerçeveli | Şekil sürgüleriyle ayarlanır | Tasarım örnekleri |
| 90'lar sedan, 2000'ler badem projektör, 2010'lar LED sedan, 2020'ler ince şerit + alt far, SUV kare, Spor çapraz, Bumerang, Pikap dikey, Ok (V) | 360–680 mm boy, 140–270 mm yükseklik | **tahmini**: modern farların ön yüz ölçüsü için güvenilir bir kaynak bulamadım, satış ilanlarında yalnızca kutu ölçüsü var |

Projektör merceği 40–80 mm (HELLA), çanak, LED, şerit ölçüleri de gerçek aralıklarda tutuluyor. Eski standart farların ölçüleri: [headlightsdepot](https://www.headlightsdepot.com/headlights-101), [SAE J1132](https://saemobilus.sae.org/standards/j1132_197601-142-mm-200-mm-sealed-beam-headlamp-unit); mercek ve far yüksekliği: [HELLA](https://www.hella.com/techworld/us/technical/automotive-lighting/headlights/).

**Şekil.** 12 aile (bant, çapraz, bumerang, kanca, iç L, dikey, ok, damla, iki kat, yuvarlak, ikiz yuvarlak, köşeli) ve her birinin kendi sürgüleri (boy, uç yükseklikleri, eğim, bacak, büküm, uç kesim açıları...), hepsi milimetre olarak. **Serbest çizim**: "Serbest çizime çevir" o anki şekli noktalara çevirir; noktayı sürükle, çizginin yanına çift tıkla nokta ekle, sağ tıkla sil, "İkinci parça ekle" ile ayrı bir açıklık ekle. Köşeler kasa ve yuva için gereken en küçük yarıçapa (9,5 mm) kendiliğinden yuvarlanır. Ayrıca dış ucun geriye kıvrılması, camın dikey kavisi, kasa derinliği, cam kenarındaki siyah baskı.

**İç parçalar** gruplar hâlinde: projektör, çanak, hücre, matris LED, LED nokta, kristal, çip, ışık bıçağı, şerit (ışık kılavuzu), kanat, halka. Her grubun türü, işlevi (gündüz, kısa, uzun, kısa+uzun, sinyal, süs), dizilimi (sıra, kenar boyu, tek), sayısı, sıra sayısı, başlangıç-bitiş yeri, yukarı-aşağı yeri, boyu (mm), açısı, stili var. Parçalar sığma kurallarıyla yerleşir: cam kenarına ve birbirine en az 2 mm; sığmayan önce %85, %70, %55'e küçülür, yine sığmazsa konmaz ve panel kaç parçanın sığmadığını yazar. Kısa far hiç sığmazsa öne küçük kısa far hücreleri kendiliğinden eklenir.

**Rastgele / Aynı şekil, yeni iç / Karıştır**: tohumlu rastgele far; şekli tutup iç parçaları yeniler; bu farı rastgele bir farla %35 karıştırır. Geri al / yinele (`Ctrl+Z` / `Ctrl+Y`), `Ctrl+S` kaydet. "Kaporta" kutusu farın etrafına aracın boyasında bir kaporta parçası koyar (yalnızca görünüm). Kayıtlar `araclar/farlar/` altına; "Blender (.glb)" sol ve sağ farı birlikte yazar.

![2010'lar LED sedan](docs/img/far_2010.png)

![Spor çapraz](docs/img/far_capraz.png)

**Ölçüm.** `tools/lamptest` parçalar arasında 0,2 mm eşiğiyle kesişme arar, camın, kasanın ve iç parçaların kapalı olduğunu ve kısa farın bulunduğunu denetler. `lamptest 50 1 lamps` ile 17 şablon, 50 rastgele far ve 16 karışım kuruldu. 83 farda kesişme, açık kenar ve eksik kısa far çıkmadı. `.vfar` dosyası kayıpsız geri okundu. [Ölçümler ve editör görüntüleri](docs/qa/far-montaj/README.md)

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

### Far ve ızgara araca nasıl takılıyor

`core/vk_lampfit.cpp` farı her araçta yeniden oturtur; hazır bir delik yoktur:

1. Far, burundaki yuva yamasına (`BAY_HEADLAMP`) göre yerleştirilir ve yüzeyin eğimine göre bükülür. Önden bakınca çizimi korunur; yuvaya sığmıyorsa küçülür (en-boy oranı en çok %12 değişir).
2. Farın kesim çizgisi (`b.cutLines`) dış sacdan, biraz genişi iç sacdan **gerçekten kesilir**. Kesiğin çevresi yeniden üçgenlenir ve eski yüzeyin üstünde kalana kadar bölünür; sacda kırıklık kalmaz.
3. `Bay_Headlamp_L` dış sacın kesildiği noktalara oturur. Tampon ile çamurluk arasındaki derz, yuvaya son 12 mm kala daralır. Sağ far için X koordinatı aynalanır ve üçgenlerin köşe sırası ters çevrilir.

**Far → Araca tak** ile seçtiğiniz farın tarifi `.vveh` içine yazılır. Izgaranın kendi gizli farları varsa editör ayrı yuvalara yer açmak için **Gömülü Muscle** ızgarasına geçer. `Ctrl+Z` farı ve ızgarayı birlikte geri alır. Bu işlem yapılmadıkça gizli farlı tasarım korunur.

`isect_kit valtorre.vkit --lamps [dosya.vfar]` iki tarafta da kesim çizgisinin boyalı sacla birleşimini, parçaların X simetrisini, üçgen yönlerini ve far parçalarının diğer parçalarla kesişmesini denetler. Dosya verilmezse 2010'lar LED sedan şablonu kullanılır. Aynı kontrol CTest içinde `lamp_mounts` adıyla çalışır.

**Izgaralar** da aynı yöntemle kesilir (`core/vk_grille.cpp`). 26 seçenek arasında spor petek, dikey şelale, gömülü muscle, çift bölmeli, arazi koruması, yedi yarık, kapalı burun ve gizli farlı boydan ızgara bulunur. Genişlik, yükseklik ve yer sürgüleri farla çakışmayacak aralıkta kendiliğinden sınırlanır.

![18 ızgara tasarımı, her biri burun sacına kesilmiş](docs/img/izgaralar.png)

`tools/fittest.cpp` bir gövdeye hazır şablonları, rastgele farları ve ızgaraları 5 farklı sürgü ayarında takar; takılamayan ve sacla kesişen her araç hatadır. Her tampon tasarımı da aynı testten geçer. Önceki 13 şablon ve 18 ızgarayla 9 gövdede yapılan ölçümde LOD1'de 2511 araç ve LOD2'de 540 ön tamponlu araçta montaj hatası ve kesişme çıkmadı. Kurulum far ve ızgara kesimiyle birlikte ortalama 0,3–0,6 sn. Ayrıntı: [docs/olcum.md](docs/olcum.md).

Eski Blender sürümü (`moduller_ornek/far_atolyesi/`) duruyor ama artık gerekmiyor.

## Boyutlar ve süreler

6 çekirdekli masaüstü, tek iş parçacığı, bu depodaki sürüm:

| | Boyut |
|---|---|
| `.vveh` araç tarifi | **yaklaşık 135 bayt** (kendi çizilmiş far varsa +100–250 bayt) |
| `valtorre.vkit` ortak kütüphane | **45,0 MB**, oyunla bir kez gelir: 14,9 MB geometri (9 gövde + 12 jant (12 jant daha kodda) + 30 modül, her biri 4 LOD; 17 far şablonu ve 26 ızgara kodda), 25,8 MB taranmış kabin malzemesi, 4,3 MB stüdyonun yolu (oyunda gerekmez) |
| `.vmesh` pişmiş araç (Lucerna, LOD0) | 2,2 MB (kütüphaneyi kullanmak istemeyen motorlar için) |

| Gövde | LOD0 | LOD1 | LOD2 | LOD3 |
|---|---|---|---|---|
| Sferza | 445 bin, 342 ms | 248 bin, 299 ms | 173 bin, 285 ms | 90 bin, 191 ms |
| Gemma | 465 bin, 297 ms | 244 bin, 266 ms | 159 bin, 250 ms | 90 bin, 181 ms |
| Lucerna | 512 bin, 326 ms | 259 bin, 284 ms | 169 bin, 281 ms | 98 bin, 147 ms |
| Solenne | 517 bin, 374 ms | 262 bin, 303 ms | 176 bin, 363 ms | 105 bin, 238 ms |
| Rocca | 566 bin, 384 ms | 288 bin, 301 ms | 189 bin, 379 ms | 115 bin, 202 ms |
| Ruvera | 471 bin, 234 ms | 243 bin, 179 ms | 165 bin, 191 ms | 81 bin, 92 ms |

Bu tablo hazır gövde yolu içindir (`runtimeBody = false`). Tariften üretimde aynı bilgisayarda LOD0 0,46–0,6 sn, LOD2 0,18–0,25 sn. Süre, kütüphane belleğe açıldıktan sonra aracın kurulması (çözme, far ve ızgaranın sacta kesilmesi, bükme, boyama), fabrika hâlinde. Bölge sürgüleri kullanılınca alanın hesabı ve üçgen bölme eklenir. Kütüphanenin açılması bir kez, ~35 ms. LOD2'den itibaren iç mekân, LOD3'te alt takım düşer.

550 araçlık bir garaj tarif olarak yaklaşık 75 KB tutar.

## Oyuna entegrasyon (Vulkan / C++)

`core/` klasöründeki bütün `.cpp` dosyalarını ve başlıklarını, `third_party/meshoptimizer/` altındaki `vertexcodec.cpp`, `indexcodec.cpp`, `simplifier.cpp` ve `allocator.cpp` ile birlikte projene ekle (C++17) ya da CMake ile `vehgen` kütüphanesini bağla.

```cpp
#include "vehgen.h"

// oyun açılırken bir kez
std::shared_ptr<vg::Kit> kit = vg::loadKitFile("valtorre.vkit");

vg::Spec spec;
vg::loadSpecFile("araclar/Valtorre Lucerna.vveh", spec);   // ~100 bayt

vg::GenOptions opt;
opt.lod = 0;                                   // 0 en detaylı ... 3 en hafif
opt.runtimeBody = true;                        // gövdeyi tariften üret (gövde tarzları ve karakter sürgüleri bunu ister)
vg::VehicleMesh car = vg::assemble(*kit, spec, opt);   // ilk kurulumu yükleme iş parçacığında yapın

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

### Parçalanma (`core/vk_damage.h`)

Sacın ezilmesi, boya hasarı ve hangi parçanın ne zaman kopacağı `core/vk_crash.h` içinde: [docs/ezilme.md](docs/ezilme.md). Aşağıdaki parça ve cam işlevleri onun altında çalışır, tek başlarına da kullanılabilir.

Arabanın ve kopan parçaların hareketi oyunun fiziğinde kalır. Kütüphane bağlantıların kopma durumunu ve önceden hazırlanan kırık camların araç başına durumunu da yönetir. [Çalışma zamanında kullanım örneği ve ölçümler](docs/qa/README.md#parçalanma-ve-oyuna-bağlama)

```cpp
#include "vk_damage.h"

auto pieces = vg::buildDamage(car);      // gövde, kapılar, kaput, bagaj, tamponlar, aynalar, farlar, tekerlekler
// her parça: kütle, ağırlık merkezi, dışbükey çarpışma gövdeleri (en çok 64 nokta),
//            bağlantılar: menteşe / kilit / cıvata / poyra, konumu, ekseni ve kopma kuvveti
auto panes = vg::findPanes(car);         // ön, arka ve yan camlar
vg::ShatterOptions so; so.hasImpact = true; so.impact[0] = x; so.impact[1] = y; so.impact[2] = z;
auto shards = vg::shatterPane(car, panes[0], so);   // kapalı, kalınlığı olan kırıklar; darbeye yakın yerde küçük
vg::removePane(car, panes[0]);           // sağlam camı kaldırır; öteki camların indeksleri geçerli kalır
vg::refinePanels(car, 0.03f);            // sac panelleri en uzun kenar 3 cm olacak şekilde sıklaştırır: bükülmeye hazır
```

![buildDamage ve shatterPane çıktısı: ayrılmış parçalar ve kırılmış camlar](docs/img/parcalanma.png)

`tools/damagetest.cpp` bunu 9 gövdede, 11 tarzın hepsini gövdelere dağıtarak ölçer (20 araç): gövdeler kapalı ve dışbükey, mesh gövdeden en çok 17 mm taşar, kırıklar kapalıdır ve alanları camın alanına eşittir. Kütle ve kopma kuvvetleri makul başlangıç değerleridir, gerçek bir araçtan ölçülmedi. Editörde `--explode 0.75` aynı görünümü çizer.

### İnce yüzey dokuları (`core/vk_detail.h`)

`vg::applyDetailUVs(car)` doku koordinatlarını yazar, `vg::detailTexture(vg::detailKind(malzeme))` pikselleri verir. Kit yüklendikten sonra çağrılmalı. `.glb` çıktısında gömülüdür, editör önizlemesi aynılarını kullanır.

- **Taramadan gelenler** (1024 ya da 2048 piksel, dikişsiz): üç ayrı deri, süet, örgü tavan, kumaş, iki halı, iki ceviz kaplama. Torpido kabuğu ve sert plastik ayrı bir plastik taraması değil, deri taramalarının daha küçük ölçülüsü.
- **Hesaplananlar** (512 piksel): lastik yanağı ve sırtı, delikli fren diski, karbon.

Her doku iki resim: `px` normal, pürüzlülük ve örtülme; taranmış olanlarda ayrıca `tone` (`toneSize` 0 değilse). `tone`, malzemenin kendi renginin nerede açılıp koyulaştığını söyler: `renk = malzeme.rengi * 2 * c * c`. Böylece tek deri taraması her renkte kullanılıyor. `slope2` uzaktan görünmeyen kabartmanın pürüzlülüğe eklenecek payı.

Oyuna bağlarken: tür sayısı 8'den 17'ye çıktı, türe göre dizi tutan kod boyutu `vg::DK_COUNT` ile açmalı. `tone` okunmazsa araç yine çalışır, yalnızca ahşap damarı ve derinin renk oynaması görünmez.

Taramalar `valtorre.vkit` dosyasının son bölümünde duruyor; eski okuyucular o bölümü görmez. `tools/kitbuild.cpp` ile yeni bir kit yapıldıktan sonra yeniden eklenir:

```
python3 tools/doku_hazirla.py valtorre.vkit [indirme klasörü]            # taramalar + stüdyonun yolu
python3 tools/doku_hazirla.py valtorre.vkit [indirme klasörü] --yolsuz   # oyun için: yol olmadan, 4,3 MB küçük
```

Kaynak: Poly Haven, CC0 (atıf ve izin gerekmez, ticari kullanım serbest): leather_red_02, leather_white, fabric_leather_02, scuba_suede, cotton_jersey, poly_wool_herringbone, caban, dirty_carpet, natural_walnut_veneer, smoked_walnut_veneer; yol: derelict_airfield_01.

`sample/vulkan_sample.cpp` tek tarifi veya aynı sahnede 12 ayrı sınıfı çalıştırır. Geometriyi GPU belleğine bir kez aktarır. Kamera turunda komut kaydından Vulkan işinin bitimine kadar geçen süreyi ölçer ve son görünümü PNG olarak yazar. Kare sayısından sonraki parametre ışık bayraklarının toplamını kabul eder. Örneğin 24 gündüz ve arka konum ışıklarını açar.

Tek araç için `impact` seçeneği sağ ön kapıyı bağlantılarından ayırır ve yan camı kırar. Kırıklar ve kapı için her adımda yalnız dönüşümler aktarılır. `intact` aynı kamerada sağlam aracı çizer. Bu iki test kontrollü itki ve kısa süreli serbest uçuş kullanır. [Vulkan hasar sonuçları](docs/qa/README.md#vulkan-ile-kopma-anı)

```
cmake -B build -DVG_BUILD_VULKAN_SAMPLE=ON
cmake --build build --config Release
build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/buyuk_gt.vveh build/gt.png 1 240 24
build/Release/vulkan_sample.exe valtorre.vkit fleet build/fleet.png 3 360
build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/spor_sedan.vveh build/impact.png 1 240 24 impact
```

![Vulkan örneği](docs/qa/fleet2.png)

## Dosya formatları

**`.vveh`** (sürüm 6): `"VVEH"`, sürüm, parametre sayısı, her parametre 1 bayt (gövde, oranlar, jant, renkler, modül seçimleri, bölge sürgüleri; bölge sürgülerinde 128 tam olarak fabrika), isim uzunluğu + isim (UTF-8), 2 bayt far tarifi uzunluğu + `.vfar` tarifi (yoksa 0), CRC-16. Sürüm 2–5 dosyaları açılır: oranlar metre olarak korunur (sürgü aralıkları genişlediği için bayt değeri değişir, en çok 1,3 mm yuvarlama), bölge sürgüleri aynı biçimi verir. İlk sürümün (formülle üretilen) dosyaları açılmaz.

**`.vkit`** (sürüm 3): gövde ve jant blokları; gövde başına yer işaretleri (bel çizgisi, teker yuvaları, ön ve arka camın alt ve üst kenarı, kaput ve bagaj yüksekliği, far ve stop merkezleri) ve modüllerin oturduğu 5×5'lik yuva yamaları; her parça 16 bit konum + 16 bit oktahedral normal olarak kuantize, meshoptimizer'ın vertex/index kodlayıcısıyla sıkıştırılmış, 4 LOD. Ayrıntı: `core/vk_format.h`.

**`.vfar`** (sürüm 1): `"VFAR"`, sürüm, şekil ailesi, ailenin sürgüleri (kimlik + değer), ölçek, kıvrılma, kavis, derinlik, baskı, kasa rengi, LED rengi, tohum, serbest çizim noktaları, iç parça grupları, isim, CRC-16. 100–250 bayt.

**`.vmesh` (sürüm 2)** tek aracın sıkıştırılmış geometrisini taşır. `vg::bakeVMesh()` varsa kütleyi (`MASS`), ardından elektrikli araç bilgisini, ekran yerleşimlerini ve süspansiyon bağlantılarını (`RIG1`) kaydeder. Eski okuyucular `RIG1` bölümünü atlar. `vg::loadVMesh()` eski dosyaları da açar. Bu dosyalarda eksik olan bilgileri almak için aracı tarifinden yeniden üretip dışa aktarın.

## Kütüphaneyi yeniden kurmak

Gövdeler, jantlar ve modüller `tools/blender_gen/` içindeki Python üreticisinden çıkar (Blender 5.0, arayüzsüz). Tek komut, bütün gövdeleri paralel üretip kütüphaneyi kurar (6 çekirdekte 9–10 dakika):

```
JOBS=4 sh tools/uret.sh              # hepsi
JOBS=4 sh tools/uret.sh gemma mods   # yalnızca bir gövde ve modüller
```

`tools/kitbuild.cpp` çıkan glTF dosyalarını okur, parçalara ayırır, yüzeyin tam normallerini (`<gövde>.nrm`) uygular, LOD'ları meshoptimizer ile üretir ve `valtorre.vkit` yazar. Far ve ızgaranın kesileceği bölge LOD1 ve LOD2'de sadeleştirilmez. Yeni bir gövde için `tools/blender_gen/archetypes.py` içine bir tarif eklemek yeterli; ölçüler izin verilen oranlara kendiliğinden çekilir.

Kütüphaneyi değiştirdikten sonra bütün ölçümler: `JOBS=5 sh tools/kontrol.sh valtorre.vkit 6`

```
build/kitbuild <araba_tasarim klasörü> valtorre.vkit
build/isect_kit valtorre.vkit [gövde#] [--visible]
build/isect_kit valtorre.vkit --lamps [dosya.vfar]
build/normcheck valtorre.vkit [gövde#]
build/sweep valtorre.vkit [rastgele ayar sayısı] [lod] [tohum] [--csv sonuc.csv]
build/audit valtorre.vkit [gövde#] [--lod n] [--csv sonuc.csv]
build/fittest valtorre.vkit [rastgele far] [gövde#]        # FIT_LOD=1 ile LOD1
build/gensweep valtorre.vkit [araç] [lod] [tohum] [gövde#]  # rastgele tarifler, bütün tarzlar
build/classtest valtorre.vkit [tarif klasörü]              # ölçüsünden 26 araç sınıfı
build/poketest valtorre.vkit araç.vveh ...                 # sacın dışına taşan iç parçalar; --pick: görüntüdeki noktada hangi parça var
build/pagetest valtorre.vkit [lod]                         # 26 tasarımın bütün seçenekleri kuruluyor mu, ışıkları tam mı
build/seattest valtorre.vkit [ilk tohum] [araç] [lod]      # sürücü yerinden: kapanan yol, delik, çıplak sac, yakın parça
build/toplu_cekim valtorre.vkit cikti_ 1 24 fr1            # yalnızca Linux: rastgele araçların toplu fotoğrafı
build/damagetest valtorre.vkit [lod] [gövde#]              # parçalar, çarpışma gövdeleri, cam kırıkları
```

## Derleme

```
# Windows (Visual Studio 2022 veya MinGW) / Linux
cmake -B build
cmake --build build --config Release
# Linux'tan Windows exe'si
cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake-mingw.cmake && cmake --build build-win
```

Kökteki `AracStudyosu.exe`, `cmake-mingw.cmake` kullanılarak Linux üzerinde Windows x64 için Release modunda derlendi. Yalnızca Windows'un kendi DLL'lerini kullanır. `.github/workflows/build.yml` her gönderimde Windows ve Linux sürümlerini derler. Windows'ta hem kökteki hem de yeni derlenen editörü Türkçe karakterli bir klasörde yazılımsal OpenGL ile sınar. Linux'ta kesişme, normal, far ve ızgara montajı, rastgele tarif, araç sınıfı, parçalanma ve tarama testlerini çalıştırır.

## Kapsam ve önceki sürümlerde yapılan denemeler

Aşağıdaki taramalar ve altı çekirdekli bilgisayardaki hız tablosu geçmiş sürümlere aittir. Güncel sonuçlar için [editör, hasar ve Vulkan raporuna](docs/qa/README.md) bakın. Yeni sürümde 26 tasarım profili var. Hepsi ölçü tablosuyla sınanıyor.

Hazır olanlar:
- Prosedürel üretilen 9 gövde (sedan, fastback, GT, süper spor, hatchback, SUV, arazi), tek parça analitik yüzeyden; kapılar, kaput ve bagaj kapağı menteşe ekseniyle açılıyor, altında kapalı motor bölmesi ve bagaj havuzu var. Hatchback ve SUV'larda bagaj kapağı camla birlikte tampona kadar iner.
- 17 far şablonu ve atölyede çizilen farlar gövdenin kendi yuvasına oturuyor. [Far montajı ölçümleri](docs/qa/far-montaj/README.md)
- 12 bölge, 22 bölge sürgüsü; araca tıklayınca bölge seçimi. Tarama testi (`build/sweep valtorre.vkit 6`): LOD1'de 675 durumda 0 hata, LOD2'de 639 durumda 0 hata.
- Oran değişikliği parçaları birbirine sokmuyor; jant değişimi kaliperle çakışmıyor.
- 4 LOD, her biri hazır.
- Far atölyesi stüdyonun içinde: gerçek ölçülü şablonlar, şekil sürgüleri, serbest çizim, iç parça grupları.

Henüz AAA seviyesinde olmayanlar:
- 26 araç sınıfı ölçüleri 1,5 cm içinde tutuyor (`classtest`) ve her sınıfın kendi ön ve arka yüzü var. Bunlar sınıf, belirli bir markanın kopyası değil; ölçüler bir kaynaktan doğrulanmadı.
- 26 sınıf dört detay seviyesinde parçalanma testinden hatasız geçiyor (`damagetest valtorre.vkit 0 araç.vveh`); far, ızgara ve tamponlar 9 gövdede 2511 araçta (LOD1) 0 takılmayan, 0 kesişen (`fittest`).
- Ön ve arka tamponlar ile ön çamurluklar ayrı parça: parçalanmada kopuyor, altından çarpışma traversi, radyatör ve motor bölmesi görünüyor. Rüzgârlıklar araca göre üretiliyor (`core/vk_spoiler.*`).
- Hız (6 çekirdek, `--bench 60`; premium kupe, minibüs, hiper spor, köşeli arazi, klasik muscle, köşeli wagon): sürüklerken 58–60 kare/sn; değişiklik ekrana ortalama 0,05–0,06 sn sonra geliyor; sürgü bırakılınca tam detay 1,3–2,4 sn sonra (önceki sürümde 0,8–1,25 sn idi, preslenmiş sac ve yeni kabinler yavaşlattı; hedef 0,15 sn, **tutmadı**). Bilgisayar başka işle meşgulken bu süreler iki katına çıkabiliyor. GPU kare süresi 1,3–1,5 ms. 26 tasarımda LOD0 0,78–1,30 milyon, LOD1 358–663 bin, LOD2 158–317 bin, LOD3 85–152 bin üçgen.
- 9 kabin düzeni birbirinden belirgin ayrı, ama koltuk iskeleti ve kapı döşemesinin ana hatları ortak.
- Gövde yüzeyleri ortak bir matematikten çıkıyor: elle modellenmiş bir yarış oyunu aracının yüzey ve kabin malzemesi zenginliğine ulaşmıyor. [Forza Horizon 6 ile farkların listesi](docs/qa/cizilmis-araclar/README.md#forza-horizon-6-ile-en-büyük-görsel-farklar)
- Yan yüzey kıvrımları gövdenin kendi hattını izler, ama serbest çizilemez. Yakın planda bazı köşelerde yansıma hafifçe kırılıyor.
- Kir ve çıkartma yok. Kütüphane bağlantı başına itkiyle kopma kararını ve cam durumunu yönetir. Sac deformasyonu ve ayrılan parçaların hareketi oyun motoruna aittir.
- Modern far şablonlarının ölçüleri tahmini. Stop, tampon, ayna ve rüzgârlıklar hazır tasarımlardan araca göre üretiliyor; far gibi serbest çizilemiyor.
- Çok uçta birleşen iki kıvrımda (ör. Corteo'da arka cam dibi) yakın planda tek tek iğne üçgenler var (gövde başına birkaç tane, çoğu 1 mm'den dar).
- Editör ve Vulkan örneği farklı ışıklandırma kullanıyor. Oyunun kendi sahnesinde görünüm ayrıca doğrulanmalı.
- Windows exe'si GitHub CI'da yazılımsal OpenGL ile açılıp kaydetme/fotoğraf testinden geçiyor; çizilmiş tasarımların sürümü gerçek ekran kartında denenmedi.

## Lisanslar

Üçüncü parti: Dear ImGui (MIT), GLFW (zlib), meshoptimizer (MIT), cgltf (MIT), stb_image / stb_image_write (MIT / kamu malı), Barlow yazı tipi (SIL OFL 1.1), Khronos başlıkları (MIT). Lisans metinleri `third_party/` altında.
