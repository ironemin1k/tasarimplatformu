# Far atölyesi: far şekilleri ve ayarlanabilir iç parçalar

İki ayrı kütüphane, bir araya gelince far oluyor:

1. **Şekiller:** 12 far ailesi, her biri kendi sürgüleriyle. İçi boş kabuk olarak çıkıyor: cam, iç kasa ve gövdedeki yuvası.
2. **İç parçalar:** 11 parça tipi (projektör, çanak, hücre, matris, LED nokta, kristal, çip, ışık bıçağı, ışık şeridi, ışık halkası, süs kanadı). Gruplar halinde kabuğa yerleşiyor. Her grubun tipi, ışık işlevi, sayısı, konumu, boyu, açısı ve stili ayarlanabiliyor.

![Şekiller, tüm ışıklar yanık](img/sekiller_hepsi.jpg)

![Şekiller, içi boş kabuk](img/sekiller_kabuk.jpg)

## Şekil aileleri

| Aile | Ne | Sürgüler |
|---|---|---|
| Bant | yatay, içten dışa incelen | boy, iç ve dış yükseklik, incelme eğrisi, dış ucun yükselmesi, uç kesim açıları, uç yuvarlaklığı |
| Çapraz | kenardan öne doğru eğik iner ya da çıkar | + çapraz açı (−35°..35°) |
| Bumerang | dış uç kenardan aşağı döner | + bacak boyu, bacak eğimi, bacak kalınlığı, büküm yarıçapı |
| Kanca | dış uç yukarı döner | bumerang ile aynı |
| İç L | iç uç aşağı iner | bumerang ile aynı |
| Dikey | köşede dik duran far | yükseklik, alt ve üst genişlik, yatıklık, uç kesimleri |
| Ok | V şeklinde, içe bakan | boy, yükseklik, kol kalınlıkları, büküm |
| Damla | badem / damla | boy, iç ve dış kalınlık, incelme |
| İki kat | ince üst şerit + ana alt far | iki parçanın kalınlığı, aradaki boşluk |
| Yuvarlak | daire ya da oval | genişlik, yükseklik, yatıklık |
| İkiz yuvarlak | yan yana iki yuvarlak | çap, aradaki boşluk |
| Köşeli | yamuk ya da altıgen | boy, yükseklik, dış uç yüksekliği, köşe yarıçapı, kenar sayısı, yatıklık |

Ortak ayarlar: farın yana doğru arkaya kaçışı, dikey kavis, derinlik, iç kaplama (tabanca metali, parlak siyah, koyu krom, titanyum), cam kenarındaki siyah baskının genişliği, LED rengi (soğuk, nötr, sıcak beyaz).

Şekiller kalın bir kalemle çizilmiş çizgi gibi kuruluyor: bir orta çizgi (düz, kırık ya da V), boyunca değişen bir kalınlık, uçlarda açılı ve yuvarlatılmış kesimler. Bir sürgü şekli kendini kesecek kadar zorlarsa şekil kabul edilmiyor, panel bunu söylüyor.

## İç parçalar

![Parça kütüphanesi](img/parcalar.jpg)

| Parça | Boy ayarı | Stiller |
|---|---|---|
| Projektör | yarıçap 14–36 mm | basamaklı çerçeve, ince halka, krom çerçeve, ışık halkalı |
| Çanak (reflektör + ampul) | yarıçap 16–40 mm | küçük, orta, büyük kapak |
| Hücre | yarım genişlik 6–16 mm | kare, altıgen |
| Matris kabı | yarıçap 4,5–10 mm | krom, saten |
| LED nokta | yarıçap 1,8–4,5 mm | siyah taban, krom taban |
| Kristal | yarıçap 4–10 mm | krom yuva, siyah yuva |
| LED çip | 6–14 mm | tek tek, bitişik |
| Işık bıçağı | boy 20–140 mm | orta, ince, kalın |
| Işık şeridi | kalınlık 3,5–8 mm | sürekli, kesik kesik |
| Işık halkası | yarıçap 10–30 mm | tek halka, çift halka |
| Süs kanadı | derinlik 6–14 mm | saten, krom, siyah |

Her grubun ayarları:

| Ayar | Ne yapar |
|---|---|
| Parça | yukarıdaki tiplerden biri |
| Işık | gündüz ışığı, kısa far, uzun far, kısa + uzun (sırayla), sinyal, ışıksız |
| Dizilim | sıra (farın orta çizgisi boyunca), kenar boyunca, tek |
| Adet, satır | kaç parça, kaç sıra |
| Başlangıç, bitiş | farın neresinden nereye (0..1) |
| Yana kayma | orta çizgiden yukarı ya da aşağı (−1..1) |
| Kenardan içeri | kenar dizilimde camdan ne kadar içeride |
| Boy, açı, stil | parçanın boyu, dönüşü (derece), görünüşü |
| Hangi parça | iki parçalı farlarda üst ya da alt |

Yerleştirme sırası listedeki sıradır: üstteki grup önce yer kapar, sonrakiler ona çarpmadan yerleşir. Sığmayan parça önce %85, %70, %55 boyuna küçülür, yine sığmazsa atlanır. Kenar boyunca giden şerit, yolundaki parçaların etrafında kesilir. Hiç kısa far yerleşmezse en başa küçük bir hücre sırası eklenir. Böylece hiçbir far kısa farsız kalmaz.

El ile yazılmış bir örnek: `ornek_lamba.json` (bumerang, iki projektör, kenar şeridi, matris, sinyal çipleri):

![El ile yazılmış örnek](img/ornek_lamba.jpg)

## Karıştırma

İki farın ayarları bir oranla harmanlanır. Aynı ailedeyse şekil sürgüleri arada bir değer alır. Farklı ailedeyse yakın olanın şekli kalır, öbürüne doğru biraz esner. Gruplar da eşleşirse sayı, konum ve boy harmanlanır. Karışım şekli bozarsa şekil yakın ebeveyne doğru geri çekilir.

![Karışım](img/karisim.jpg)

## Temizlik

Her far kurulduktan sonra ölçülür: iki parça birbirini kesiyor mu, açık ya da manifold olmayan kenar var mı, yuva bir parçaya değiyor mu. Test: 400 rastgele far + 150 rastgele karışım (`test_550.json`).

| Ölçüm | Sonuç |
|---|---|
| Hatalı far | 0 / 550 |
| Kesişen yüz, açık kenar | 0 |
| Kısa farı olmayan far | 0 |
| Yuva ile far arası en küçük boşluk | 3,3 mm |
| Ayrı parçalar arası en küçük boşluk | 0,2 mm (bir parçanın kendi içindeki LED ile tabanı) |
| Üçgen sayısı | 7.890 ile 59.822 arası, ortalama 29.639 |
| Far başına parça | ortalama 14 |

## Kullanım

### Blender paneli

Kurmadan denemek: Blender'da Scripting sekmesinde `panel_ac.py`'yi açıp Run Script. Kalıcı kurmak: `far_atolyesi.zip`, Edit > Preferences > Add-ons > Install from Disk. Panel 3B görünümde N tuşuyla açılan yan çubukta **Far** sekmesinde.

- **Rastgele, ◀ ▶:** tohumdan yeni far. "Şekilde kal" açıksa aile değişmez.
- **Canlı:** her sürgüde far yeniden kurulur.
- **Sadece kabuk:** içi boş hali. **Yuvayı göster:** gövde tarafı oyuk.
- **Şekil:** aile ve sürgüleri.
- **İç parçalar:** grup listesi. + ile tip seçip ekle, − sil, çoğalt, yukarı ve aşağı taşı. Seçili grubun bütün ayarları altta.
- **Karıştır ve dışa aktar:** A, B tohumu ve oran. Kesişme kontrolü, glb + yuva + json dışa aktarma, ayarları json olarak kaydet ve yükle.

### Komut satırı

```
blender -b -P far_atolyesi/atolye.py -- --seed 7 --out cikti
blender -b -P far_atolyesi/atolye.py -- --aile bumerang --seed 3 --out cikti
blender -b -P far_atolyesi/atolye.py -- --spec ornek_lamba.json --out cikti
blender -b -P far_atolyesi/atolye.py -- --mix 1 22 0.5 --out cikti
blender -b -P far_atolyesi/atolye.py -- --kabuk dikey --seed 1 --out cikti
blender -b -P far_atolyesi/atolye.py -- --parcalar --out cikti
blender -b -P far_atolyesi/atolye.py -- --test 200 --mixes 50 --out cikti
blender -b -P far_atolyesi/atolye.py -- --sheet bant:10,capraz:4 --hepsi --out cikti
```

## Hazır dosyalar

- `kabuklar/`: 12 ailenin her birinden bir içi boş kabuk (`kabuk_<aile>.glb`), yuvası (`_yuva.glb`) ve kesim çizgisi (`.json`).
- `parcalar/`: her parça tipi ayrı glb: bütün stiller, küçük, orta ve büyük boy. Önü +X'e bakıyor, kök düğümde `tip`, `stiller`, `boy_araligi` bilgisi var.
- `ornek_farlar/`: dört tam far (glb + yuva + json). json'da farın ayarları, yerleşen her parçanın tipi, ışığı, konumu, boyu ve açısı ve gövdeye açılacak kesim çizgisi var.

Eksenler, lamba malzemeleri (`Lamp_DRL`, `Lamp_Low`, `Lamp_High`, `Lamp_Turn_Front`, yanık parlaklık `lamp_on` extras'ında) ve sağ far için Y'de aynalama önceki örnekle aynı. İki parçalı farlarda (iki kat, ikiz yuvarlak) cam, kasa ve yuva tek nesnede iki ayrı kabuk olarak duruyor.

## Bilinen sınırlar

- Far boyu şimdilik sürgüyle veriliyor. Seçilen kasanın `bays.json` kesim çizgisine otomatik oturtma, gövdelerin olduğu ev bilgisayarında yapılacak.
- Görüntülerdeki yeşil panel sadece sunum için, dosyalara girmiyor.
- Panel arka planda çalıştırılarak ve her parçası çizdirilerek denendi. Blender arayüzünde gözle denenmedi, ilk açılışta bir düğme yanlış yerde durabilir.
