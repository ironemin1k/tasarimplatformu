# Kabin ve gövde oranları

[26 tasarımın önce ve sonra ölçüleri](olcum.csv) · [Önceki sürüş incelemesi](../surus/README.md)

Karşılaştırma `34f36ce` sürümünden başlıyor. Her iki sürümde de aynı `valtorre.vkit`, tasarım numarası ve `20261223` tohumu kullanıldı. Görseller editörden, LOD0 düzeyinde. Sınıf sabit, renk ve donanım rastgele. Üretim kuralları değiştiği için aynı tohumla seçilen parçalar da değişebilir.

## Silüet

Tek bir altın oran uygulamak spor otomobilin alçak tavanıyla minibüsün dik kabinini birbirine yaklaştırırdı. Tavanın başladığı ve bittiği noktaları, ön ve arka camın eğimini ve yan camların kapılara dağılımını her gövdenin akslarına ve omuz çizgisine göre ayarladık. Tavan yüksekliği değiştiğinde cam alt çizgisi de kısmen onu izliyor.

| Önce | Sonra |
|---|---|
| ![S21 tek yüzey gibi okunan yan camlar](once_21_s.png) | ![S21 camların arasındaki taşıyıcılar ve daha kalın tavan kenarı](sonra_21_s.png) |
| ![S08 pikapta dar ön cam ve geniş arka cam](once_8_s.png) | ![S08 kapı ve kasa ayrımıyla hizalanan çift kabin](sonra_8_s.png) |
| ![S09 minibüste kesintisiz cam şeridi](once_9_s.png) | ![S09 daha geniş sürücü camı ve ayrı yolcu camları](sonra_9_s.png) |
| ![S06 hatchback üzerinde erken biten tavan](once_6_s.png) | ![S06 arka aksa uzanan tavan ve dikleşen arka cam](sonra_6_s.png) |
| ![S24 crossover üzerinde basık yan camlar](once_24_s.png) | ![S24 sürücü tarafında genişleyen görüş alanı](sonra_24_s.png) |
| ![S02 sedanda ince uçla biten kapı camı](once_2_s.png) | ![S02 geniş arka direk ve belirgin kapı kolları](sonra_2_s.png) |
| ![S06 yuvarlak farlar](once_6_f.png) | ![S06 daha uzun ön cam ve yatay far ailesi](sonra_6_f.png) |

## Cam açıklıkları

Ölçüler mm cinsinden. Her hücrede önceki ve yeni değerler yer alıyor. Buradaki ön ve arka camlar sol kapıların **yan camları**. Genişlikleri iki camın ortak yükseklik aralığının ortasından yatay kesit alarak ölçtük. Direk eğimli olduğundan iki ayrı sınırlayıcı kutu yanıltıcı olur. Son sütun iki saydam yüzey arasındaki mesafeyi, yani sac ve iki siyah seramik kenarın toplamını gösteriyor.

| Tasarım | Ön yükseklik | Ön genişlik | Arka genişlik | Camlar arası |
|---|---:|---:|---:|---:|
| S02 sedan | 382 → 392 | 601 → 671 | 779 → 922 | 60 → 88 |
| S06 hatchback | 366 → 407 | 582 → 842 | 927 → 784 | 60 → 108 |
| S08 pikap | 536 → 443 | 637 → 834 | 929 → 721 | 60 → 140 |
| S09 minibüs | 599 → 563 | 386 → 608 | 1140 → 1060 | 60 → 140 |
| S21 arazi | 679 → 551 | 870 → 984 | 921 → 760 | 60 → 140 |
| S24 crossover | 343 → 396 | 577 → 778 | 913 → 771 | 60 → 108 |

CSV değerleri LOD1 son geometrisinden alındı. Boş alanlar arka kapısı bulunmayan modelleri gösteriyor. `driving_clearance` testi iki yanda, ortak yüksekliğin %35, %50 ve %65 seviyelerinde yan camları denetliyor. Bu sınırlar bu model seti için görsel regresyon kontrolleridir.

## Kapılar ve iç mekân

![S09 kapılar açıkken basamak, koltuklar, cam altı ve direk birleşimi](acik_9.png)

Kapı açıkken cam altındaki sac kapıyla hareket ediyor. Ön koltuğun boyuna konumu orta direğe bağlı. Yüksek kabinlerde oturma yüzeyi baş mesafesi elverdiğince yükseliyor. Direk kaplaması ve üst kemer bağlantısı cam aralığının eğimini izliyor. Minibüsün dış çıtası ön teker açıklığına girmeden sonlanıyor.

## Maliyet ve hasar

- 24 sınıfın ölçü ve dışa aktarma testi geçti. 120 araçlık LOD3 taraması hata bildirmedi. Ralli sedanında iki tohumda ön tampon üzerinde katlanan yüzeyler bulduk. Rastgele üretimde bu pakete daha sığ bir tampon atadık. Elle seçim açık.
- Tüm araç için LOD1 ortalaması 415.312 üçgenden 419.861 üçgene çıktı (+%1,10). En büyük oransal artış S09 minibüste (+%4,07). İkinci bir pres çizgisini her araca ekleyen denemede bazı modeller 100 binin üzerinde ek üçgen gerektirdi. Düz yan yüzeylerde mevcut gövde çizgilerinin derinliğini ayarladık.
- Kapı kolu, çevre çerçevesi dahil, yan yüzey işlemlerinden önce LOD0/1/2/3 için 352/220/132/88 üçgen kullanıyor. Eskiden her düzeyde 600 üçgendi.
- 26 araçta sağ ön kapı, ön tampon, kaput ve sağ ön teker sırayla ayrıldı. Araç başına dört cam kırıldı. Toplam 104 ayrılma ve 104 cam kırılmasında bağımsız kontrol aracının durumu korunup sıfırlama doğrulandı. Bu deney bağlantı ve cam durumunu sınar. Oyun içindeki dinamik ezilme ve sürücü temasları ayrıca denenmeli.

## Tekrarlama

```powershell
.\AracStudyosu.exe --design 9 --seed 20261223 --shot minibus --views sf --size 960 540 --noui --lod 0
.\AracStudyosu.exe --design 9 --seed 20261223 --shot acik.png --doors 1 --yaw 1.84 --pitch 0.16 --dist 3.9 --target 0.65 0.97 0 --size 960 540 --noui --lod 0
ctest --test-dir build-surus -C Release -R 'class_export|driving_clearance|distant_mesh' --output-on-failure
.\build-surus\Release\roadtest.exe valtorre.vkit 120 build-surus/trafik.csv new 3 1234
```

Önceki tarifleri yeniden üretirken temel yüzeyler, kapı kesimleri ve cam sınırları değişebilir. Kaydedilmiş bir modelin eski silüetini aynen tutmak için o sürümün dışa aktarılmış geometrisini saklayın.

## Kalan görsel sınırlar

- Pikapta ve kısa arazi modelinde ön panelin ortasındaki ızgara bazı far paketlerinin yanında küçük kalıyor. Yakın kamerada kaput ile ızgara arasındaki geniş boş yüzey hâlâ belirgin.
- Minibüsün açık kapı görüntüsünde arka koltukların ince ayakları ve düz taban görünüyor. Bağlantı kapakları, gerçek sürgülü kapı mekanizması ve eşik fitili ayrıntısı eksik.
- Stüdyo çekimleri camın yağmur altında, gece farlarında veya çevre yansımalarıyla nasıl okunacağını göstermiyor. Gerçek oyun kamerası, hasarlı kapının iç kesiti, sürücü görüşü ve LOD değişimi ayrıca incelenmeli.
