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
- **Kabin:** iki yuvarlak gösterge, ortada tek saat, üç tırtıllı düğme, ceviz kaplama, karbon sırtlı koltuklar. Cam tavan ön camdan arka cama kadar sürer.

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

## Yüzey denetimi

![Yansıma çizgileri](zebra.jpg)

Çizgiler panel aralıklarından kırılmadan geçiyor. Kaputun ortasındaki hafif salınım bilinçli sırttan geliyor.

| Sınama | Sonuç |
|---|---|
| `handtest`: dört detay düzeyi, normaller, lambalar, boyanın ulaşması | geçti |
| `leaktest`: 48 noktadan bakıp yalnız arkası görünen sac arar | aracın binde 2,5'i (ilk hâli 12,1) |
| `seattest`: sürücü koltuğu | delik %0,00, görünen sac %0,07, yolun kapanan kısmı %3 |
| `drivetest`: ön tekerler ±30° dönük ve 50 mm yaylanmış | çarpma yok |
| `damagetest`: 38 parça, 59 çarpışma gövdesi, 5 cam | 0 hata |

| Detay | Üçgen |
|---|---|
| LOD0 | 1,25 milyon |
| LOD1 | 513 bin |
| LOD2 | 207 bin |
| LOD3 | 128 bin |

## Modüle giren yenilikler (sonraki araçlar da kullanır)

- **`core/vk_net`**: bir aracı metinle, kesit kesit çizdirip eğriliği sürekli yüzeylere çeviren çekirdek. Paneller bu yüzeylerden kesilir; kenarları gerçek sac gibi kıvrılır, aralıkların içi doludur. Çizim örneği: `tools/yuzeyler/levriero.txt`.
- **`P_HAND`**: elle çizilmiş araç tarifte tek sayıdır. `handSpec`, `handNames`, `handCount`.
- **`core/vk_script.h`**: göstergeler ve armalar için yuvarlak hatlı yazı takımı (basılı ya da kabartma).
- **`leaktest`, `handtest`** ve stüdyoda **yansıma çizgileri**. `seattest`, `drivetest` ve `damagetest` artık bir `.vveh` dosyasını da sınar.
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
- Koltuk derisinde dikiş var ama kullanım izi, kırışık ve kir yok.
- LOD0 1,25 milyon üçgen: aynı karede çok sayıda araç varsa uzaktakilerde LOD1 ve altı gerekir.
- Gerçek bir ekran kartında ve oyunun içinde denenmedi.
- "Levriero" ve "Valtorre" adları web'de araç adı olarak bulunmadı, ama bu bir marka tescil araştırması değildir.
