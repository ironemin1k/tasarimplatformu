# Cetonia: ortadan motorlu hiper spor, V12

Adı bir böcekten geliyor: *Cetonia*, sırtı metal yeşili parlayan, kınkanatlı altın böcek. Arabanın bütün fikri bu: parlak bir kabuk, altında koyu bir gövde, kanat gibi açılan bir sırt.
4,50 m uzunluk, 2,70 m dingil arası, 2,01 m genişlik (aynalarla 2,24), 1,14 m yükseklik, 1320 kg. Tarifi 128 bayt (`presets/cetonia.vveh`); çizimi `tools/yuzeyler/cetonia.txt`.

Buradaki görüntüler arabanın oyuna giden üçgenlerinden, stüdyonun **Gerçek ışık** kipiyle alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var.

![Önden üç çeyrek](on.jpg)
![Arkadan üç çeyrek](arka.jpg)
![Yandan](yan.jpg)

| | |
|---|---|
| ![Far](far.jpg) | ![Stop ve egzoz](stop.jpg) |
| ![Jant, karbon seramik fren](jant.jpg) | ![Motor: V12](motor.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Yolcu tarafı](kabin2.jpg) |
| ![Kapılar açık](kapilar.jpg) | ![Yukarıdan](yukaridan.jpg) |
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |

Aynı araba 45 km/s'te yarım önden çarpınca (stüdyonun hızlı görüntüsü):

![Çarpmadan sonra](carpma.jpg)

## Önce ve sonra

Solda bir önceki ortadan motorlu arabamız Razza ve stüdyonun eski görüntüsü, sağda Cetonia; açılar ve sahne aynı.

![Önce ve sonra](once-sonra.jpg)

## Tasarımın fikri

- **Kabuk ve gövde.** Metal yeşili kabuk, koyu titan gövdenin üstünde yüzer. Aralarındaki tek dikiş burundan başlar, içinde farı taşır, yanda hava girişini açar, arkada stop bandı olup kapanır.
- **Kınkanatlar.** Motor kapağı iki kanattır; aralarında damla biçimli cam, altında motor. Kapılar öne ve yukarı açılır.
- **Yüzler.** Farda dört kristal mercek ve bir ışık çizgisi, arkada altıgen örgünün ortasında ikiz egzoz.
- **Kabin.** Kum rengi deri, koyu yeşil süet, tunç ve karbon. Devir saati ortada, iki yanında küçük ekranlar. İki koltuğun arasından geçen karbon yol, arkadaki motora çıkar.

## Bu araba için modüle eklenenler

Hepsi modülde durur, sonraki arabalar da kullanır.

| Yer | Eskiden | Şimdi | Sayfadaki sözü |
|---|---|---|---|
| Işık | araba kendini yansıtmaz, ızgaranın içi gökyüzü gibi parlar | gerçek ışık izleme; hızlı görüntüde ve oyunda köşe başına açıklık | [isik.md](../../isik.md) |
| Far ve stop | camın arkasında çizgi ve kutu | ışığı büken dolu cam mercekler, arkasında led çipleri | `kristal` |
| Fren | düz çelik disk | karbon seramik: gerçek delikler, gömlek, havalandırma kanalları | `fren tip=karbon` |
| Jant | beş somun | tek merkez kilidi; kol aralarında karbon zar | `kilit`, `jant on=` |
| Motor | sınıfına göre hazır blok | on iki emme borulu gösteri V12'si, ısıdan renklenen titan borular, altın folyo, arka makaslar | `motor tarz=yaris` |
| Kesim çizgileri | keskin kıvrımda köşeyi taşırıyordu | yüzeyi ince adımla izler | `satir … ince` |
| Küçük ekranlar | geniş ekranın sayfası sığmıyor, yazılar üst üste biniyordu | kare ekrana özel iki sayfa | `sayfa=karehiz`, `kareisi` |

Çarpmada iki eski kusur da düzeldi: yandan çarpan köşe boş çamurluk ağzından geçerken çarpma erken bitiyordu; sarkan ızgaranın köşesi yolun içine giriyordu (sarkan her parça artık gerçek alt kenarıyla ölçülür, eski arabalarda da). Egzoz borusunun içinden geçen örgü de kaldırıldı (`izgara … egzozsuz`; Razza ve Gheppio'da da düzeldi).

## Ne arabadan gelir, ne stüdyodan, neyi oyun yapmalı

| | |
|---|---|
| **Arabadan gelir** (oyuna olduğu gibi gider) | bütün yüzeyler, far ve stop mercekleri, jant, fren, kabin, motor, alt taban; malzeme değerleri ve desenleri; açıklık verisi; ezilme ve sürüş verisi |
| **Yalnız stüdyoda** | "Yol" sahnesi ve ışığı, **Gerçek ışık** kipi, fotoğrafların netliği |
| **Oyunun çizicisi yapmalı** | açıklıkla yansımayı kapatan iki satır, dolu cam mercek satırları, yeni malzeme adları; varsa ışın izleme ([isik.md](../../isik.md)). Bunlar yoksa araba yine doğru kurulur, ama ızgaralar parlar ve farların içi boş görünür |

## FH6 ve GTA 6 ile yan yana

Karşılaştırma yayımlanmış görüntülerle ve gözle yapıldı; oyunların kendi arabaları ölçülmedi.

- **O düzeyde:** gövde yüzeyi ve yansıma akışı, panel aralıkları, farın içi, jant ve fren, motor bölümü, kabinin biçimi ve ayrıntısı; **Gerçek ışık** kipindeki fotoğraf.
- **Yaklaştı, tam değil:** stüdyonun hızlı görüntüsü. Izgara, çamurluk ve kapı araları artık doğru kararıyor; arabanın kendi üstündeki keskin yansıma yok.
- **Henüz değil:** lastik, disk, karbon ve kalıp plastiğin dokusu taranmış değil, hesapla üretiliyor (deri, süet ve halı taranmış). Kullanılmış araba izi, toz ve çamur yok.
- **Denenmedi:** gerçek ekran kartında ve oyunun içinde. Ad yalnız internette arandı, marka tescil araştırması yapılmadı.

## Sayılar

| | |
|---|---|
| Üçgen, LOD0 / 1 / 2 / 3 | 1,57 milyon / 638 bin / 254 bin / 128 bin |
| 0-100, son hız, 100'den duruş, viraj | 2,95 sn, 348 km/s, 27,9 m, 1,15 g (`surustest`) |
| Sac kusuru | sacdan taşan parça yok (`skintest`), sacın ters yüzü araba görüntüsünün binde 2,9'unda (`leaktest`; sınır 3) |
| Sürücünün gözü | 0 kusur (`seattest`), camsız görünen kabin yüz binde 2 (`camtest`) |
| Çarpma, hasar, hareket | temiz (`crushtest`, `damagetest`, `harekettest`) |
| Bütün sınamalar | 153 / 153 geçti; 26 tasarım, rastgele arabalar ve elle çizilen 15 eski araba birebir aynı kaldı. Razza ile Gheppio'da yalnız egzozun içinden geçen örgü kaldırıldı |
