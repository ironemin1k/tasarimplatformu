# Rastgele araçlarda sürüş ve model kontrolü

Bu sayfadaki ölçüler `34f36ce` sürümüne aittir. [Sonraki kabin ve gövde değişikliklerini karşılaştırın.](../kabin/README.md)

Karşılaştırmanın başlangıcı `2fb4302`. Aynı `valtorre.vkit` ile 26 sınıfın her birinde `randomSpec(kit, 20261223, sınıf)` çalıştırıldı. Her tarif dört görüntü ayrıntı düzeyinde üretildi. [104 satırlık ölçüm tablosu](olcum.csv) aynı sınıf ve tohumun önceki ve yeni sonuçlarını eşleştiriyor. Rastgele üretim kuralları değiştiği için bazı tariflerin parçaları da değişti.

## Aynı tohumun görüntüleri

| Önce | Sonra |
| --- | --- |
| ![Dar ızgara içine sıkışan dört optik](orig17_n.png) | ![Klasik muscle üzerinde bağımsız farlar](17_n.png) |
| ![Aile SUV kapısındaki çapraz çöküntü](orig31_f.png) | ![Daha sığ yan pres ve daha uzun aks aralığı](R31_f.png) |
| ![GT burnunda üst üste iki hava girişi](orig32_f.png) | ![GT burnunda alt giriş](R32_f.png) |

İlk satır sınıf 17, tohum 20261223. Diğer iki satır serbest sınıf seçiminde 1916164511 ve 1903024754. Görüntüler editörün LOD0 çıktıları. Klasik modelin dar orta ızgarası duruyor. Dört optiğin yerleşimi artık bu açıklığın genişliğine bağlı değil.

| S24 kompakt crossover | S25 aile SUV |
| --- | --- |
| ![Kompakt crossover profili](24_s.png) | ![Aile SUV profili](25_s.png) |
| 2,675 m aks aralığı, 4,470 m uzunluk | 2,910 m aks aralığı, 4,877 m uzunluk |

Önceden her ikisinin aks aralığı 2,800 m ve uzunluğu 4,692 m idi. Bu örnekte aynı boya ve benzer omuz çizgisi kaldı. Aks aralığı, arka çıkıntı, tavan, kabin, ayna ve tekerlekler ayrıştı.

| S08 pikap, LOD0 | Aynı araç, LOD3 |
| --- | --- |
| ![Kasa zemini ve kabin, yakın model](08_lod0.png) | ![Kasa zemini ve kabin, trafik modeli](08_lod3.png) |
| 947.083 üçgen | 133.259 üçgen |

Pikabın iç döşemesi artık kabinin sonunda bitiyor. Kasa zemini arka davlumbazların üzerinde kalıyor. Boyalı kasa yanlarını plastik ayrıntılarla aynı oranda sadeleştirmek, arka çamurluğun üzerinde üçgen biçimli bir yansıma oluşturuyordu. Kasa şimdi diğer boyalı panellerle aynı işlemden geçiyor. Yakınlaştırılan LOD3'te tavan kenarı, jant ve yazılarda ayrıntı kaybı hâlâ görülebiliyor.

## Ölçüm

| Ölçüt | Önce | Sonra |
| --- | ---: | ---: |
| LOD1 sağ ön lastik, 15° dönüşte kesişen araç | 26/26 | 0/26 |
| LOD1 sağ ön lastik, +30° veya −30° dönüşte kesişen araç | 26/26 | 0/26 |
| LOD1 sağ ön lastik, 50 mm sıkışmada kesişen araç | 23/26 | 0/26 |
| LOD1 sağ ön lastik, 30° dönüş ve 50 mm sıkışmada kesişen araç | 26/26 | 0/26 |
| LOD1 sağ ön lastik, düz konumda 100 mm sıkışmada kesişen araç | 26/26 | 0/26 |
| LOD0 ile LOD3 arasında toplam kütle farkı, medyan | 144,77 kg | 0,00 kg |
| LOD3 iki ön sinyal yüzeyi de bulunan araç | 17/26 | 26/26 |
| LOD3 ayna sinyali bulunan araç | 0/26 | 14/26 |
| Sıfır alanlı üçgen, dört LOD toplamı | 50.268 | 0 |
| LOD3 tampon ayrıntısı, medyan üçgen | 16.809,5 | 6.315 |
| LOD3 tampon ayrıntısı LOD2'den pahalı araç | 26/26 | 0/26 |
| LOD3 araç toplamı, medyan üçgen | 174.757 | 117.924,5 |

Tampon ayrıntısı `Bumper_F_*` ve `Bumper_R_*` parçalarını kapsıyor. Boyalı `Bumper_Cover_*` yüzeyi bu sayıya dahil değil. Araç toplamında ön ve arka tekerlek ikişer kez sayılıyor. Sıfır alan testi tam sıfır vektörel çarpımı sayıyor. Sinyal sayısı iki yanda işlevsel malzeme atanmış yüzeyleri ölçüyor. Bu ölçüm her görüş açısından görünürlük veya fotometrik yeterlilik göstermiyor.

## Süspansiyon ve direksiyon

`drivetest` LOD1'de dört tekerleğin gerçek `Tyre_Rubber` üçgenlerini göbek etrafında döndürüyor ve yukarı öteliyor. Kesişim toleransı 0,5 mm. Her ön tekerlekte sekiz, her arka tekerlekte üç sabit poz sınandı. 26 sınıfta toplam 572 kontrolde temas görülmedi. Ön tekerlekler ±30° dönüşte 50 mm, dört tekerlek de düz konumda 100 mm sıkışmayı geçti.

**30° dönüş ile 100 mm sıkışma birlikte uygulandığında temas hâlâ mümkün.** Oyunun yükleme sırasında her tekerlek ve direksiyon açısı için ayrı sınır hesaplayabilmesi amacıyla `vk_damage.h` içine şu işlev eklendi.

```cpp
// mesh, hasarsız fizik modeli. wheelIndex, mesh.wheels dizisindeki sıra.
const float travelMetres = vg::wheelBumpLimit(mesh, wheelIndex, steerRadians);
```

İşlev dönen lastiği enine 16 şeride ayırıyor. Her şeritte lastiği çevreleyen silindirin yukarı hareketinde gövde üçgenleriyle ilk teması hesaplıyor. Varsayılan üst sınır 100 mm, pay 3 mm. Sonuç, yuvarlak omuzlarda gerçek boşluktan küçük çıkabilir. Başlangıçta çakışma veya eksik lastik verisi varsa sıfır döner. İşlev süspansiyon ayarını kendiliğinden değiştirmez.

İki ön tekerlekte ±30° için 104 hesap yapıldı. Sınırlar 59,28–100 mm, medyan 63,13 mm çıktı. Her değer tam milimetreye aşağı yuvarlandı ve o konumda gerçek lastik üçgenleriyle yeniden sınandı. Bu ek kontrollerde kesişim görülmedi. Lastik esnemesi, kamber, süspansiyon bağlantılarının yayı, ara açılar ve darbe sırasındaki deformasyon bu sonuçlara dahil değil.

## Kapı ve yan cam denemesi

![S17 üzerinde sağ ön kapının serbest kalması ve yan cam parçaları](impact.png)

Vulkan örneğinde S17 LOD1, 1280 × 720 ve 60 kare ile çalıştırıldı. Sağ ön kapıda üç bağlantı, kapıyla taşınan iki parça ve önceden hazırlanmış 136 cam parçası vardı. Örnek bir ayrılma kaydetti. Bu sahne kapı ile camın davranışını gösteriyor. Sürekli sac ezilmesi ve aynı araca ikinci darbe ayrıca denenmeli.

Son derlemede 12 araçlık sabit LOD3 sahnesinde 1.359.558 üçgen ve 57,62 MiB yerleşik tampon ölçüldü. RTX 5060 Ti, 1920 × 1080, MSAA 4× ve 120 karede ortanca süre 0,604 ms, 95. yüzdelik 0,727 ms oldu. Aynı denemede tüm araçları üretip birleştirmek 12,65 saniye sürdü. Araçları sürüşten önce hazırlamak ve yüklemeyi kareler arasında dağıtmak gerekiyor.

Kapı denemesinde ayrılma karesi 0,377 ms sürdü. 60 karenin hiçbiri 16,67 ms'yi aşmadı. Ölçüm sırasında başka testler de çalışıyordu. Bunlar tek çalıştırmanın değerleri. Sahnelerde yol, şehir, hareketli trafik yapay zekâsı ve oyun fiziği yok.

## Oyuna aktarım ve sınırlar

- S00'ın arka tamponu iki lastiğe de giriyordu. Tampon presi teker açıklığına son 120 mm içinde kademeli olarak azaltıldı. Çok kısa arka çıkıntı ve geniş lastik bir araya geldiğinde arka darbe kutusunun bağlantı plakası da içeri alınıyor.
- Prosedürel gövdenin varsayılan kütlesi, metre cinsinden uzunluk × en × (180 + 65 × (yükseklik − 1,45)) ile tahmin ediliyor. Oyunda ölçülmüş bir değer varsa `DamageOptions::curbMassKg` ile tekerlekler dahil toplam kg verilebilir. VMSH v2 dosyasındaki isteğe bağlı `MASS` alanı tahmini saklar. Alanı taşımayan eski dosyalar yüzey alanı hesabını kullanır.
- Araç oluşturulurken tek bir fizik ve hasar modeli kurulmalı. Görsel LOD geçişlerinde o modelin mafsalları, çarpışma şekilleri ve hasar durumu korunmalı. Toplam kütle sabit kalsa da her LOD'dan yeniden hesaplanan parça merkezleri, atalet ve temas şekilleri değişebilir.
- 24 numaralı ızgara, klasik muscle için 20 numaralı gizli far ızgarası ve muscle için 2 numaralı stop otomatik paketlerden çıkarıldı. Elle düzenleme ve eski tariflerin parça numaraları korunuyor. Araç montajında eksik ön sinyal lens bandına eklenebildiğinden eski tarifin görünümünde küçük fark olabilir.
- Bu filtreler hukuki güvence sağlamaz. Oyunun resmî araç listesi için incelemeden geçmiş sürümlü tarifleri ayrı tutun. Serbest üretim ve oyuncu dosyaları kendiliğinden bu listeye girmemeli. Bu değişiklik oyun tarafında yayın onayı veya hak takibi sistemi kurmuyor.
- Gövde, kapı, pikap kasası, çamurluk, arka kapak ve tampon kaplamasında LOD3 sadeleştirme eşiği 0,25 mm. Panel sınırları korunuyor. Motor kaputu ve aynalarda bu ek işlem yok. LOD3 medyanı yaklaşık 118 bin üçgen. Açık dünya trafik yoğunluğu ve gerçek oyunun GPU bütçesi ayrıca ölçülmeli.

## Tekrar çalıştırma

Windows x64 Release derlemesinde dokuz CTest testi ve editörün `--selftest` denemesi geçti. Son LOD3 taramasında 120 araç için `roadtest` hata bildirmedi. Bu kontroller otomatik ölçütlerle sınırlı. Her tohumun estetik açıdan onaylandığı anlamına gelmiyor.

Windows Release derlemesinden sonra depo kökünde çalıştırın.

```powershell
ctest --test-dir build -C Release --output-on-failure
build/Release/roadtest.exe valtorre.vkit --recipes
build/Release/drivetest.exe valtorre.vkit
build/Release/gensweep.exe valtorre.vkit 12 2 1
build/Release/roadtest.exe valtorre.vkit 120 traffic.csv new 3 1234
./AracStudyosu.exe --design 17 --seed 20261223 --shot klasik --views nfs --size 960 540 --noui --lod 0
```

`roadtest --recipes` sınıf başına 256 tohumda paket kurallarını ve tekrarlanabilirliği denetler. `drivetest` tekerlek testlerine ek olarak altı sınıfta dört LOD arasında kütle, far bağlantıları, sinyaller, toplam üçgen sayısı ve tampon maliyetini kontrol eder. `gensweep` dokuz temel gövdede 12'şer uç ayar birleşimini sınar. Önceki Linux denemesinde Lucerna ve Rocca üzerinde görülen taşmalar için kaputun ortasındaki alçak bölüm de davlumbaz boşluğu hesabına alındı.

120 araç taraması sırasında 2454034692, 321995064 ve 4174713066 tohumlarında ön sinyal şeridi için ayrılan bölge lensin dışında kalıyordu. Bu üç tohum kalıcı teste eklendi. Böyle bir durumda şerit, lensin alt dış köşesine en yakın kenardan itibaren çevreyi izliyor.
