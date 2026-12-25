# Levriero: oyunun amiral gemisi

Uzun kaputlu, önden V12'li GT. Adı İtalyanca **tazı**. 4,69 m uzunluk, 2,82 m dingil arası, 2,03 m genişlik (aynalarla 2,22), 1,25 m yükseklik, 1645 kg.
Diğer 26 tasarımdan farkı: gövdesi, camları, lambaları, jantları, kabini ve motoru sürgülerden değil, tek tek çizilmiş yüzeylerden geliyor. Tarifi 129 bayt (`presets/levriero.vveh`).

Buradaki görüntülerin hepsi aracın gerçek üçgenlerinden, stüdyonun kendi çizicisiyle alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var.

![Önden üç çeyrek](on.jpg)
![Yandan](yan.jpg)
![Arkadan üç çeyrek](arka.jpg)

## Tasarımın fikri

- **Koşan tazı.** Ağırlık arka tekerin üstünde: kaput uzun, kabin geride, omuz çizgisi ön tekerin üstünde yükselip kapıda iner ve arka çamurlukta yeniden kalkar. Karın çizgisi solungaçta doğar, arka tekere doğru yukarı çekilir.
- **Tek kalem darbesi.** Marka çizgisi kaputun kenarında başlar, farın gündüz ışığı olur, omuzda sürer, kuyrukta stopun ışığıyla kapanır.
- **Badem biçimi** her yerde tekrar eder: far, ağız, örgü ızgaranın gözleri, jantın ikiz kolları. Ağzın ilk çizimi yamuktu ve gerçek bir markanın ızgarasını andırıyordu; yüzü kendine ait olsun diye baştan çizildi.
- **Kabin:** badem yuvanın içinde iki yuvarlak gösterge, orta konsolda üç küçük saat, tırtıllı düğmeler, ceviz kaplama, karbon sırtlı koltuklar. Cam tavan ön camdan arka cama kadar sürer.

| | |
|---|---|
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |
| ![Yukarıdan](yukaridan.jpg) | ![Yere yakın](alcak.jpg) |
| ![Far](far.jpg) | ![Stop](stop.jpg) |
| ![Jant ve fren](jant.jpg) | ![Yüzey: solungaç ve kapı](yuzey.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Göstergeler](gosterge.jpg) |
| ![Kaput açık: V12](motor.jpg) | ![Kapılar açık](kapilar.jpg) |
| ![Gece, önden](gece-on.jpg) | ![Gece, arkadan](gece-arka.jpg) |

![Dört renkte](renkler.jpg)

## İkinci tur: yakından bakınca

İlk çekimler yakından eleştirildi, aynı açılardan yeniden çekildi. Solda ilk hâli, sağda şimdiki.

![Önce ve sonra](once-sonra.jpg)

| Yer | Kusur | Şimdi |
|---|---|---|
| Far | içi soluk ve boş, mercekler hayalet gibi, gündüz ışığı düz beyaz şerit | nervürlü metal gövdelerde kubbeli mercekler, bronz halkalar, prizmalı ışık şeridi, koyu mat yuva |
| Stop | kanatlar eşitsiz, geri vites ışığı havada, bagaj kenarında basamak | eşit aralıklı kavisli kanatlar, yuvasına oturan oluklu geri vites camı, düz kenar |
| Kabin | yolcu tarafı boş, konsol düz levha, kapı kolu yapıştırma | torpido gözü, tutamak, küçük saatler, düğmeler, ahşap kapak, kolçak, paspas, eşik; kapı kolunun yuvaları |
| Göstergeler | yuva köşeli, dikiş boncuk gibi, simit kadranları kapatıyor | yuvarlak yuva, ince dikiş; sürücü gözünden iki kadran da tam görünüyor |
| Motor bölümü | siyah kutuda havada biten parçalar, kaputun içi yok | gövde renginde iç çamurluk, amortisör kuleleri, radyatör, kayış, kelepçeli hortumlar, kaputun iskeleti ve keçesi |
| Kapı ve solungaç | kapı çizgisi üstte dalgalı, solungaç düz levha | düz kapı çizgisi, 8 cm derin kanal ve eğik kanatlar |
| Jant ve lastik | kollar çembere küt bitiyor, yanak yazısız | kollar açılarak çembere akıyor, kabartma yazı |
| Ön köşeler | geniş ve boş | farın altında ışığı kıran yanak formu, kesin dönen alt dudak |
| Aynalar | kalın siyah ayak | iki ince kol |

Aynı turda, listede olmadan bulunanlar: kaputun cama yakın köşesi çamurluktan 1 cm yüksekte duruyordu (şimdi en çok 3 mm, çoğu yerde 1 mm'nin altında), amortisör kulesi ön tekerin üstünden görünüyordu, bagaj döşemesinin ucu ve derz şeritleri sacdan 2-3 mm taşıyordu, kadran ve cıvata gibi küçük parçaların bir bölümü ters yüze bakıyordu, aynaların uçları açıktı. Ortak lastiğin yazısı ve omuz blokları bütün tasarımlarda ters yüze bakıyordu: stüdyo iki yüzü de çizdiği için görünmüyordu, arka yüzleri ayıklayan bir oyunda kaybolurlardı.

Farın mavisi araçtan değil sahneden geliyor: camda gökyüzü yansıyor. Stüdyo ışığında aynı far gri ve saydam görünüyor.

## Yüzey denetimi

![Yansıma çizgileri](zebra.jpg)

Çizgiler panel aralıklarından kırılmadan geçiyor. Ön köşede, farın altındaki yanakta çizgiler sıklaşıyor; form orada bilerek dönüyor.

| Sınama | Sonuç |
|---|---|
| `handtest`: dört detay düzeyi, normaller, lambalar, boyanın ulaşması | geçti |
| `leaktest`: 48 noktadan bakıp yalnız arkası görünen sac arar | aracın binde 1,5'i (birinci turda 2,5; ilk hâli 12,1) |
| `skintest`: sacın altında kalması gerekirken üstüne taşan parça arar | yok |
| `seattest`: sürücü koltuğu | delik %0,00, görünen sac %0,06, yolun kapanan kısmı %4 |
| `drivetest`: ön tekerler ±30° dönük ve 50 mm yaylanmış | çarpma yok |
| `damagetest`: 38 parça, 59 çarpışma gövdesi, 5 cam | 0 hata |

| Detay | Üçgen |
|---|---|
| LOD0 | 1,54 milyon |
| LOD1 | 636 bin |
| LOD2 | 224 bin |
| LOD3 | 135 bin |

## Modüle giren yenilikler (sonraki araçlar da kullanır)

- **`core/vk_net`**: bir aracı metinle, kesit kesit çizdirip eğriliği sürekli yüzeylere çeviren çekirdek. Paneller bu yüzeylerden kesilir; kenarları gerçek sac gibi kıvrılır, aralıkların içi doludur. Çizim örneği: `tools/yuzeyler/levriero.txt`.
- **`P_HAND`**: elle çizilmiş araç tarifte tek sayıdır. `handSpec`, `handNames`, `handCount`.
- **`core/vk_script.h`**: göstergeler ve armalar için yuvarlak hatlı yazı takımı (basılı ya da kabartma).
- **`leaktest`, `skintest`, `handtest`** ve stüdyoda **yansıma çizgileri**. `net_shot --backs` bir sacın ters tarafı görünüyorsa onu pembe boyar; oyun arka yüzleri ayıklıyorsa delik olacak yerler böyle bulunur. `seattest`, `drivetest` ve `damagetest` artık bir `.vveh` dosyasını da sınar.
- **Stüdyo** Levriero ile açılır. Boya, kaplama, jant, kaliper, döşeme ve cam tonu değişir; oran ve kalıp sürgüleri bu aracı değiştirmez ve bunu söyler.

## Oyunun çizicisinden istenenler

Oyunun kendi çizim kodu buradan görülemedi; bu liste aracın taşıdığı verilere göre yazıldı. Aynı işi yapan örnek GLSL kodu: `editor/renderer.cpp`.

1. **İki katlı boya.** Metalik taban (`base`, `metallic`, `roughness`, `flakes`) ve üstünde ayrı bir vernik parlaması (`clearcoat`, `clearcoatRoughness` = 0,02). Tek katla çizilirse araba plastik görünür.
2. **Keskin çevre yansıması.** Bu araba yansımalarıyla yaşar. En az 512 px ortam yansıması, mümkünse aracın yanından güncellenen; ışın izleme varsa önce boyada ve camda.
3. **Temas gölgesi ve ortam örtmesi.** Panel aralıkları, solungaç ve çamurluk içi bununla derinleşir.
4. **Camlar** ayrı geçişte, Fresnel yansımasıyla ve arkadaki kabin görünerek. `opacity` camın tonudur.
5. **Işıklar** malzeme bayraklarıyla yanar (`MF_LIGHT_*`), hafif parlama (bloom) ister. Yolu aydınlatan ışıkların yeri `SKT_Light_*` noktalarıdır.
6. **Sacların arkası.** Modülün sözleşmesi parçaların çift yüzlü çizilmesidir. Bu araçta görünebilen sacların arkası da örüldü, yani arka yüz ayıklama açık olsa da içinden bakılmaz.
7. **İnce dokular** (deri, süet, halı, karbon) malzeme adıyla gelir: `core/vk_detail.h`.

## Zayıf kalan yerler

- Lastik yanağı, fren diski ve kalıp plastiği hâlâ taranmamış, hesapla üretilen yüzeyler.
- Ön dudak ve eşikteki karbon gökyüzünü fazla parlak yansıtıyor; dokusu taranmış değil, hesapla üretiliyor.
- Koltuk derisinde dikiş var ama kullanım izi, kırışık ve kir yok.
- LOD0 1,54 milyon üçgen: aynı karede çok sayıda araç varsa uzaktakilerde LOD1 ve altı gerekir.
- Gerçek bir ekran kartında ve oyunun içinde denenmedi.
- "Levriero" ve "Valtorre" adları web'de araç adı olarak, lastikteki "AMUTUMA" da lastik markası olarak bulunmadı; ama bu bir marka tescil araştırması değildir. Lastik yazısı bütün tasarımlarda aynı. Sol tekerler sağın aynadaki hâli olduğu için iki yönden de aynı okunan bir kelime olmak zorunda.
