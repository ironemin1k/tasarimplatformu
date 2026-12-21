# Far üretici: karıştırılabilir far parçaları

Tek bir far yerine bir far **kataloğu**: her far, ~500 baytlık bir "genom"dan (sayılar ve seçimler) üretilir. Aynı tohum her zaman aynı farı verir, iki far birbirine karıştırılabilir, her farın gövdedeki yuvası da kendisiyle birlikte çıkar.

![Katalog, ışıklar yanık](img/katalog_yanik.jpg)

![Katalog, ışıklar kapalı](img/katalog_kapali.jpg)

## Katalog

| Parça | Seçenekler | Ayarlar |
|---|---|---|
| Far çizgisi | sürekli bir aile | boy 48–66 cm, iç ve dış yükseklik, incelme eğrisi, uç yuvarlaklığı, uçların eğimi, arkaya kaçış (sweep), dikey kavis, derinlik |
| Ana far | projektör, çanak (reflektör), kare hücre | adet (projektör ve çanak 1–3, hücre 4–7), çap, yerleştiği bölge, krom süs stili |
| Gündüz ışığı imzası | köşebent, kaş, L, tam halka, çift çizgi | kalınlık, kenardan içeri mesafe |
| Süs bölgesi | matris kapları (küçük krom), dikey saten kanatlar, boş | adet, sırası (sinyalin önünde ya da arkasında) |
| Sinyal | her farda, sıralı turuncu çip dizisi | çip sayısı 8–14, çip eni, fardaki yüksekliği |
| Kaplama | iç kasa: tabanca metali, parlak siyah, koyu krom, titanyum | cam kenarındaki siyah baskının genişliği |

Ana far tipleri:
- **Projektör:** krom ya da saten çerçeveli, içinde parabolik çanak, önünde düzlem-dışbükey mercek.
- **Çanak:** gerçek parabol (odak = R²/4D), odakta ampul, önünde krom kapak.
- **Kare hücre:** krom huni + cam blok, ince farlarda bile sığan sıra sıra mikro mercek görünümü.

## Karıştırma

İki farın genomu `t` oranında harmanlanır: sayılar arası değer alır, seçimler (ana far tipi, imza, süs, kaplama) `t` olasılıkla ikinci farın olur. Aşağıda 4 numaralı far ile 8 numaralı far, t = 0; 0,25; 0,5; 0,75; 1:

![Karışım 4 ve 8](img/karisim_4_8.jpg)

## Temizlik nasıl garanti ediliyor

Her parça yerleşmeden önce kurallarla sığdırılır: farın çizgisine olan uzaklık (gündüz ışığı bandı + 3,5 mm), camın 8 mm arkası, komşu parçalarla aralık. Sonra bitmiş far ölçülür: hiçbir iki parça birbirini kesmemeli, açık kenar ve manifold olmayan kenar olmamalı, yuva hiçbir parçaya değmemeli. Ölçüm tutmazsa parçalar küçültülüp far yeniden kurulur. Ana far hiç sığmazsa önce daha küçük, sonra kare hücreye düşer; çift gündüz çizgisi ana fara yer bırakmıyorsa tek çizgiye iner.

Test: 500 rastgele far + 200 rastgele karışım (`test_700.json`):

| Ölçüm | Sonuç |
|---|---|
| Hatalı far | 0 / 700 (hepsi ilk denemede temiz) |
| Kesişen yüz | 0 |
| Açık ve manifold olmayan kenar | 0 |
| Parçalar arası en küçük boşluk | 0,2 mm |
| Yuva ile far arası en küçük boşluk | 3,4 mm |
| Üçgen sayısı | 27.352 ile 53.488 arası, ortalama 37.123 |

## Kullanım

Blender 4.2 ya da yenisiyle (ya da `pip install bpy`):

```
blender -b -P far_uretici.py -- --seed 7 --out cikti
blender -b -P far_uretici.py -- --mix 4 8 0.5 --out cikti
blender -b -P far_uretici.py -- --test 200 --mixes 50 --out cikti
blender -b -P far_uretici.py -- --sheet 1-12 --lit --out cikti
```

Her far için üç dosya çıkar:
- `far_0007.glb`: sol far (sağ far için Y'de aynala). Kök düğüm `MOD_Headlamp_L`, extras: `module`, `bay`, `mirror_for_right`, `genome`.
- `far_0007_yuva.glb`: gövde tarafı yuva (boyalı dudak + far tası), önceki örnekteki gibi kesim çizgisi + içe dönen kenar.
- `far_0007.json`: genom, ölçüm sonucu, kesim çizgisi (Blender ve glTF eksenlerinde), farın kabaca boyutu.

`ornekler/` klasöründe 1, 3, 8, 11 numaralı farlar ve 4×8 karışımı hazır duruyor.

Eksenler ve lamba malzemeleri önceki örnekle aynı: 1 birim = 1 m, Blender'da +X ileri, glTF'de −X ileri. Lamba malzemeleri `Lamp_DRL`, `Lamp_Low`, `Lamp_High`, `Lamp_Turn_Front`; yanık parlaklık malzemenin `lamp_on` extras'ında. Birden çok projektörde kısa ve uzun far sırayla dağılır.

## Oyunda tohumla saklamak

Bir aracın farı için genomu (ya da sadece tohumu) saklamak yeter. Platformda "far" bölgesine bir tohum kaydırıcısı ve "karıştır" düğmesi eklenip Blender'da ön üretilen bir far kütüphanesinden (ör. 256 far) seçim yapılabilir.

## Bilinen sınırlar

- Gövdeye oturtma şimdilik sabit bir boy için. Seçilen kasanın far yuvasına sığdırmak için kasanın `bays.json` kesim çizgisini hedef alıp çizgi ayarlarını ona uyduran bir adım gerekiyor (evdeki bilgisayarda gövdelerle birlikte yapılmalı).
- İç kasa düz bir yüzey. Katmanlı iç kaplama (parça çevresinde çerçeveler) bir sonraki adım olabilir.
- Görüntülerdeki yeşil panel sadece sunum için, dosyalara girmiyor.
