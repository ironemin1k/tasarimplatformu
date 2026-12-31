# Araç Stüdyosu doğrulama raporu

[Son sürüm: 26 çizilmiş tasarım, art arda 24 rastgele araç, sürücü görüşü, farlar ve ölçümler](cizilmis-araclar/README.md)

[Ön ve arka farlarda çeşitlilik ve gerçekçilik: tasarlanan farlar, iç maske, 224 üretilen stop ve ölçümleri](far-cesitlilik/README.md)

## Ghiro'nun süspansiyonu ve `.vmesh` dosyasından yükleme

| Görüntü | Ölçüm |
|---|---|
| [Windows editöründe gövde](vmesh/ghiro-windows.png) | Ghiro LOD 1 modelinde MinGW derlemesi bazı panel sınırlarını bulamıyordu. Tavan, ön cam ve kapılar geri geldi. Windows ve Linux'ta üçgen sayısı 579.918 oldu. |
| [Sol ön süspansiyon](vmesh/ghiro-suspansiyon.png) | Eski dışa aktarımda tekerlek yükselirken taşıyıcı yerinde kalıyordu. Yeniden kaydedilen dosyada taşıyıcı 44 mm yükseldi ve aracın 26 bağlantısı da hareket etti. |
| [Amortisörün üst bağlantısı](vmesh/ghiro-amortisor.png) | Aynı yeni dosya iki hareket hesabıyla açıldı. Üst bağlantının yana kayması bu konumda 105,6 mm'den 0,001 mm'nin altına indi. |
| [Kabin ekranı ve elektrikli araç bilgisi](vmesh/ghiro-kabin.png) | Çerçeve, dosyadan okunan 182 × 182 mm ekranın dört köşesini gösteriyor. Hasar sistemi Ghiro'yu elektrikli olarak tanıdı. |
| [18 araç ve dört ayrıntı düzeyi](vmesh/ghiro-testler.png) | 72 dosya yeniden açıldı. LOD 0–2'de 2.592 üst bağlantı ölçümünün tamamında kayma 0,001 mm'nin altında kaldı. LOD 3'te süspansiyon geometrisi üretilmiyor. |

Yakın çekimler için Ghiro LOD 1 dosyalarında aynı kamerayı ve aynı `MotionState` değerlerini kullandık. Ön tekerleklerin yön açısı 0,32 radyan, sol tekerleklerin yükselmesi 44 mm, sağ tekerleklerin alçalması 17 mm ve kamber değişimi 0,012 radyandı. Parçaları ayırt etmek için test görünümünde kaportayı, jantı ve lastiği gizleyip bazı parçalara renk verdik.

Tabloda her araç için 12 konumun en yüksek değeri yer alıyor. Her tekerlekte −40, 0, +40 ve +44 mm hareketle ön tekerleklerde −0,32, 0 ve +0,32 radyan yön açılarını denedik. Her amortisörün gövde tarafındaki bağlantı noktasını (`Link::a`) parçanın hareket matrisiyle dönüştürüp ilk konuma uzaklığını ölçtük.

Sürekli denetimde `build/harekettest valtorre.vkit hand` direksiyon tam kırıldığında ve tekerlekler 40 mm yükseldiğinde üst bağlantının 1 mm'den fazla kaymasını hata sayar. `build/classtest valtorre.vkit` dosyaya yazılan bağlantıları, ekranları ve elektrikli araç bilgisini yeniden yükleyip karşılaştırır.

Windows x64 editörünü Wine üzerinde aynı Ghiro tarifiyle iki kez çalıştırdık. Önceki MinGW derlemesinde panel sınırlarını eşleştiren hesap 32 bitlik `long` aralığını aşıyordu. Izgara anahtarlarını 64 bite çıkardık ve eksik gövdeyi gösteren küçük resimlerin yeniden oluşturulmasını sağladık. Aynı görüntüyü Windows'ta almak için proje dizininde şu komutu çalıştırın.

```powershell
.\AracStudyosu.exe --shot Ghiro.png --size 1840 1060 --el 17 --lod 1 --surus yay:0.12 --env 0
```

## Gövde işçiliği: arka yüz, kanat ağzı, iz genişliği (önceki sürüm)

Bu sürüm çizilmiş kalıpların arka yüzüne, kanat ağzına ve iz genişliğine dokunur. Aşağıdaki ölçümler aynı makinede, bir önceki sürümle (8780e3a) yan yana alındı.

| Kontrol | Önceki sürüm | Bu sürüm |
|---|---:|---:|
| Parça çakışması olan araç (26 tasarım + 74 rastgele, LOD1) | 6 | 0 |
| Ayrı parça çifti çakışması | 14 | 0 |
| CI çakışma testi (336 + 336 araç) | 0 | 0 |
| 12 mm eşiğini aşan sac ezik izi, 90 araç LOD2 (tohum 1234) | 1 | 0 |
| Aynı, 300 araç LOD1 (tohum 777) | 1 | 0 |
| gensweep 40 × 9 gövde, LOD2: hatalı araç | 3 | 3 (aynı üç araç) |
| Boyu, eni, yüksekliği, dingili ve lastiği 1,5 cm içinde olan sınıf | 24 / 24 | 24 / 24 |

**Ne değişti**

- **Arka yüz artık düz değil.** Arka panelde stop hattının altında bir omuz ve ortada çökük bir plaka yuvası var. Derinlik kalıp tipine göre 6 ile 44 mm arasında değişir; arazi aracı ve pikapta neredeyse yok, kama ve GT'de en derin. Amblem ve yazı bu yüzeyin düz kalan şeridine oturur.
- **Kanat ağzı.** Çamurluk şişkinliği artık tekerleğin üstünde ve yanında farklı mesafede sönüyor. Eskiden şişkinlik her yönde aynı kısa mesafede bitiyor, ağız kenarında sert bir kırık bırakıyordu.
- **Orta motorlu araçta arka çamurluk köşesi.** Pres hattının inceltilmesi kıvrımı keskin bir kenardan bölüyordu. 13 mm'lik ezik buradan geliyordu. Kıvrımı bölen kenarlar artık bölünmüyor.
- **14 çakışma** giderildi: pikap kasasının iç parçaları tampon cebine, hatchback halısı tampon cebine, ızgara ızgara-yuvasının dışına, motor kapak klipsleri kaputa taşıyordu.
- **Orta motorlu kuyruk.** Arka yüz içeri alındığında motorun arka hortumu amblem çevresinde görünüyordu. Motor bölmesi aynı derinlik kadar kısaltıldı.

| Arka yüz, önce / sonra | |
|---|---|
| ![Büyük GT ve spor sedan](arka-once-sonra-1.jpg) | ![Kama ve modern spor](arka-once-sonra-2.jpg) |

![Kanat ağzı, üst sıra önce, alt sıra sonra](kanat-once-sonra.jpg)

**Gerçek araçlarla karşılaştırma**

Gerçek araç taraması bulunamadı. TUM'un DrivAer verisi yalnız istekle veriliyor; Cranfield'in figshare'deki DrivAer paketi bu ortamdan indirilemedi. Bu yüzden kalıplar taramayla değil, yayımlanmış iz genişliğiyle karşılaştırıldı. Gövde eni değişmedi; tekerlekler gerçek araçtaki yerlerine kaydı ve çamurluk gerektiği kadar genişledi.

| Kalıp | Ölçü kaynağı | Ön iz: önce → sonra (gerçek) | Arka iz: önce → sonra (gerçek) |
|---|---|---|---|
| Kama spor | ortadan motorlu V10 spor | 1,532 → 1,602 (1,668) | 1,547 → 1,563 (1,620) |
| Spor sedan | orta sınıf spor sedan | 1,513 → 1,549 (1,550) | 1,527 → 1,547 (1,589) |
| Uzun burun klasik | 1960'lar uzun burunlu kupe | 1,361 → 1,270 (1,270) | 1,398 → 1,270 (1,270) |
| İtalyan GT | dört kişilik GT | 1,528 → 1,583 (1,585) | 1,544 → 1,560 (1,560) |
| Klasik muscle | 1969 model büyük kupe | 1,650 → 1,516 (1,516) | 1,642 → 1,504 (1,504) |
| Hafif coupé | hafif spor kupe | 1,417 → 1,459 (1,460) | 1,438 → 1,456 (1,460) |
| Köşeli wagon | 1980'ler station | 1,463 → 1,430 (1,430) | 1,466 → 1,360 (1,360) |
| Modern spor | Chevrolet Corvette C7 | 1,482 → 1,544 (1,600) | 1,508 → 1,526 (1,565) |

Ölçüler metre. Kaynaklar: cars-data.com (Giulia, Corvette C7, 1980'ler station), auto-data.net (Huracán, GranTurismo, RX-7, E-Type), ultimatespecs.com (Charger 1969). Kama ve modern sporda gerçek ize ulaşılamadı, çünkü daha geniş iz çamurluğu 5 cm'den fazla şişirmek demekti. Büyük GT, ralli sedan ve arazi kalıplarında iz verisi kullanılmadı. Kalıplar kurgusal Valtorre çizgisini korur; gerçek markaların biçimi kopyalanmadı, yalnızca iz genişliği alındı.

![12 kıyas sınıfı, önden: üst üç sıra önce, alt üç sıra sonra](on-once-sonra.jpg)

**Bilinen eksikler**

- gensweep'teki üç hata önceki sürümde de vardı: Lucerna #21 ve Sovrana #26'da iç parça sacın 2-3 noktada üstüne çıkıyor, Rocca #27'de 12 nokta lastiğin içinde. Bu sürümde düzeltilmedi.
- Taramayla karşılaştırma yapılmadı. Kanat ve arka yüz kıvrımları hâlâ elle çizilmiş eğrilerden geliyor.
- GPU'da ve gerçek Windows makinede ölçülmedi. Exe CI'da çalıştırıldı.

Yeniden üretmek için: `FIT_LOD=1 fittest valtorre.vkit 0 --cars 74 --detail`, `roadtest valtorre.vkit 90 out.csv new 2 1234`, `roadtest valtorre.vkit 300 out.csv new 1 777`

## Çizilmiş gövde kalıpları (önceki sürüm)

Gövde artık 22 çizilmiş kalıptan kuruluyor. Her kalıbın kendi omuz çizgisi, planı, burnu, kuyruğu ve cam hattı var. Rastgele üretim yakın bir kalıbı karıştırıyor ve parçaları yalnızca aracın sınıfından seçiyor. Kalıplar **Gövde → Gövde kalıbı** bölümünde. Bu bölümün altındaki ölçümler, aksi yazmıyorsa bir önceki sürüme aittir.

| 12 rastgele araç (tohum 201–212, seçilmedi) | 12 kıyas sınıfı, arkadan |
|---|---|
| ![Rastgele](rastgele-12.jpg) | ![Arka](kalip-arka.jpg) |

| Kontrol | Önceki sürüm | Bu sürüm |
|---|---:|---:|
| Parça çakışması olan araç (26 tasarım + 74 rastgele, LOD1) | 28 | 6 |
| Ayrı parça çifti çakışması ([tam liste](cakisma.csv)) | 83 | 14 |
| Kurma süresi p50, aynı makine, 16 araç, iki tekrar | 829 / 834 ms | 696 / 697 ms |
| Boyu, eni, yüksekliği, dingili ve lastiği 1,5 cm içinde olan sınıf | 24 / 24 | 24 / 24 |

İki sürümde aynı tohumlar farklı araçlar üretir. Bu yüzden rastgele araçlar bire bir değil, küme olarak karşılaştırılır.

**Bilinen eksikler**

- 90 rastgele aracın 5'inde, hep orta motorlu tipte, arka çamurluk ağzı ile marşpiyel köşesinde 13 mm'lik bir kenar ezik eşiğini (12 mm) aşıyor.
- Kalan 14 çakışma: klasik uzun burunda far yuvası, pikapta kasa kapağı ve birkaç rastgele araçta tampon içi.
- Kalıp eğrileri elle çizildi. Gerçek araçların taramasıyla karşılaştırılmadı. Yalnız dış ölçüler denetlendi.
- Bu sürüm GPU'da ölçülmedi. Vulkan örneği ve kapı parçalanması yazılım çizicisinde (llvmpipe) hatasız çalıştı, bu bir kare hızı kanıtı değildir.
- 250 büyük, 250 orta ve 250 küçük hata hedefine ulaşılmadı. Yeni denetim önceki sürümde 83 ayrı çakışma buldu.

Yeniden üretmek için: `FIT_LOD=1 fittest valtorre.vkit 0 --cars 74 --detail`

**Durum**

Editör 26 sınıftan tekrarlanabilir araç üretiyor. Far, stop, gövde, dışa aktarma ve hasar kontrolleri aşağıda ayrı ayrı gösteriliyor. Model sadakati ve açık dünya performansı hâlâ doğrulanmadı. Görselleri doğrudan editör ve Vulkan örneği üretti. Görüntülere sonradan rötuş yapılmadı.

[Karşılaştırma için 24 düzenlenebilir araç tarifi](recipes/) · [Eski sürümdeki tüm kayıtlar](once.csv) · [CTest](ctest.txt) · [Vulkan ölçümleri](vulkan.txt) · [12 araç aynı sahnede](fleet.txt)

## Nasıl denenir

1. Kök klasördeki `AracStudyosu.exe` dosyasını yanındaki `valtorre.vkit` ile çalıştırın.
2. **Gövde → Yeni tasarım** bölümünde sınıf seçince örnek açılır. **Rastgele araç üret** aynı sınıfın oranlarını ve uyumlu parça gruplarını değiştirir. **Tüm sınıflar** seçiliyken gövde de değişir. **Tekrar üret** düğmesi aynı sınıf ve aynı tohumla aynı tarifi kurar. **Örnek** temel tasarıma döner.
3. **Parçalar** bölümünde kaporta panellerini ve kırık camı gösterebilirsiniz. Arka yüz bölümünde dörtlü ve geri vites, alt çubukta far ve fren bulunur. Elle parça seçimi serbesttir. Sınıf kuralları rastgele üretime uygulanır.
4. **Kaydet** tarifi saklar. Pişmiş mesh ve GLB dışa aktarma sağlam aracı tam ayrıntıyla kurar. Parçalanma görünümü kaydı değiştirmez. [Çalıştırılabilir dosyanın kendi testi](editor-smoke.txt) kayıt, yükleme, iki dışa aktarma, bölge seçimi ve 13 far şablonunu kapsar.

![Editör içinde minibüs](ui6.png)

## Görsel karşılaştırma

| Konu | Önce | Güncel |
|---|---|---|
| Ön far | ![Önceden far](head0.png) | ![Projektör ve hücreler](head2.png) |
| Stop ve bagaj | ![Merkeze toplanan yansıma](back0.png) | ![Ayrı optikler ve düzeltilmiş yüzey normalleri](back2.png) |
| Fastback | ![Önceki kuyruk](gt0.png) | ![Yeni arka hat](gt1.png) |
| Minibüs | ![Önceki minibüs](van0.png) | ![Yeni kapak ve tampon](van1.png) |
| 1903024754 tohumu | ![Spor araçta ticari ayna](legacy1.png) | ![Yeni üreticinin seçtiği GT](random1.png) |

Son satırda üretim kuralı gövdeyi de değiştirir. Diğer satırlar ilgili profil ve geometri değişikliklerini birlikte gösterir. Özellikle ön çamurluk ve tampon geçişinde bazı açılardan hâlâ sert yansımalar görülüyor. Minibüsün camı ve klasik otomobillerin burunları daha fazla tasarım çalışması gerektiriyor.

| Gece, fren, dörtlü ve geri vites | Rastgele tasarım, tohum 1234 |
|---|---|
| ![Stop kanalları](lampNight.png) | ![GT örneği](seed1234.png) |

## Hata kayıtları

[Denetim özeti](roadtest.txt) ve [2.979 satırlık CSV](once.csv) temel sürüm `82a5790` için iki başlangıç tohumu kullanır. İlk akışta 1.400 araç, ikinci akışta 360 araç üretildi. 1.656 farklı tohumda en az bir kayıt var. Önem derecelerini bu çalışma için belirledim. Her satır bir tarifte tek kontrolün başarısızlığını temsil eder. Aynı neden çok sayıda araçta görülüyor. 750 bağımsız yazılım kusuru tespit edilmiş sayılmaz.

| Önem | Kontrol | Kayıt |
|---|---|---:|
| Büyük | Bir veya iki tarafta geçerli üçgenli fren ışığı kanalı eksik | 299 |
| Orta | Arka konum ışığı eksik | 608 |
| Orta | Arka sinyal eksik | 562 |
| Orta | Geri vites ışığı iki tarafta da eksik | 1.195 |
| Küçük | Ayna ağında sıfır alanlı üçgen | 315 |

Toplam 299 büyük, 2.365 orta ve 315 küçük kayıt var. Işık maskesinde 1 sol, 2 sağ, 3 iki taraf, 0 hiçbir taraf demektir. Ayna satırındaki değer üçgen sayısıdır. Işık testleri gerçekten atanmış malzemeyi ve sıfırdan büyük yüzey alanını denetler. Işık dağılımı, görünürlük açısı ve fotometrik doğruluk ölçülmedi.

- İkinci akıştaki 360 eski tarifin 335'inde bulgu vardı. Aynı tarifler yeni geometri koduyla yeniden kurulduğunda 0 bulgu çıktı. İlk 1.400 eski tarifin tamamı yeniden çalıştırılmadı.
- Yeni üreticide 400 rastgele araç LOD2 seviyesinde kuruldu. Kayıt, sonlu koordinatlar, geçerli indeksler, panel ezikleri, montaj, lamba kanalları, ayna üçgenleri ve seçili sınıf kurallarında 0 bulgu çıktı. Tarama süreleri diğer testlerle örtüştüğü için hız karşılaştırmasına uygun değil.
- LOD3 taramasında [ilk 12 araçtan üçünde](distant-before.csv) tampon ve marşpiyelde, yüzey normalleriyle aynı doğrultuya yaklaşan kenarlar bulundu. İkinci sadeleştirme artık boyalı tamponu koruyor. Tekerlek açıklıklarında panel sınırlarının ve keskin dönüşlerin örnek aralığı sınırlandı. Aynı ilk 12 aracı da kapsayan 100 araçlık tekrarda 0 bulgu çıktı. Kenarın uzunluk eşiği 12 mm, iki uçtaki normalle mutlak iç çarpım eşiği 0,85.
- [6.656 tarif denemesi](recipes.txt) 26 sınıfta 0–255 tohumlarını kapsıyor. Tekrarlanabilirlik, stil, geçerli modül indeksleri, ayna, kaput, spoyler ve çeşitlilik kontrol edildi. Bu aşamada her tarif için mesh kurulmadı. Paket sayacı özel far yuvasını farklı bir kimlik olarak sayar.
- [69 far testi](lamp6.txt) kurulum, kısa far, kesişim, açık kenar ve yüzey bütünlüğünü kontrol ediyor. Günlükte bazı tasarımlarda yerleşim sırasında elenen iç parçalar da görülüyor.
- [24 sınıf testi](cl6.txt) temel tarif, ölçüye uydurma, LOD1 gövde ve pişmiş mesh geri okumasını denetliyor. Konum toleransı her eksende 0,1 mm. Parça, üçgen indeksleri, alt ağlar, menteşe ve ışık bayrakları da karşılaştırılıyor.

## 12 referans sınıfı

Her sınıf yalnız boyut olarak (uzunluk, en, yükseklik, dingil mesafesi, lastik çapı) yayımlanmış ölçülere oturtulur; biçim, ızgara, far ve stop hiçbir markadan alınmaz. Sınıf hedefleri depodaki ölçü tablosundan gelir. Uzunluk, genişlik, yükseklik, dingil mesafesi ve ortalama lastik çapı için analitik tolerans 1,5 cm. Bu kontrol gövde üzerindeki her noktanın gerçek araca uzaklığını ölçmez. Marka modellerinin taramalarıyla veya kalibre edilmiş silüetleriyle eşleştirme yapılmadı. Örnekler markasızdır. Küçük görseller editörün OpenGL görünümünü gösterir.

| Örnek | Örnek |
|---|---|
| **12**<br>[Kama hiper spor](recipes/kama_spor.vveh)<br>![Kama hiper spor](kama_spor.png) | **13**<br>[Büyük GT](recipes/buyuk_gt.vveh)<br>![Büyük GT](buyuk_gt.png) |
| **14**<br>[Spor sedan](recipes/spor_sedan.vveh)<br>![Spor sedan](spor_sedan.png) | **15**<br>[Uzun burunlu klasik](recipes/uzun_burun_klasik.vveh)<br>![Uzun burunlu klasik](uzun_burun_klasik.png) |
| **16**<br>[İtalyan GT](recipes/italyan_gt.vveh)<br>![İtalyan GT](italyan_gt.png) | **17**<br>[Klasik muscle](recipes/klasik_muscle.vveh)<br>![Klasik muscle](klasik_muscle.png) |
| **18**<br>[Ralli sedanı](recipes/ralli_sedan.vveh)<br>![Ralli sedanı](ralli_sedan.png) | **19**<br>[Hafif rotor motorlu coupé](recipes/hafif_kupe.vveh)<br>![Hafif rotor motorlu coupé](hafif_kupe.png) |
| **20**<br>[80'ler köşeli wagon](recipes/koseli_wagon.vveh)<br>![80'ler köşeli wagon](koseli_wagon.png) | **21**<br>[Köşeli arazi](recipes/koseli_arazi.vveh)<br>![Köşeli arazi](koseli_arazi.png) |
| **22**<br>[Kısa arazi](recipes/kisa_arazi.vveh)<br>![Kısa arazi](kisa_arazi.png) | **23**<br>[Önden motorlu modern spor](recipes/modern_spor.vveh)<br>![Önden motorlu modern spor](modern_spor.png) |

## Vulkan ölçümleri

Windows ve MSVC Release, Ryzen 5 3500X ve RTX 5060 Ti. Örnek sahnede kamera tam tur döner. Her test önce 24 kare ısınır. Zamanlayıcı komut kaydından GPU bitiş sinyaline kadar çalışır. Görüntüye aktarma ve PNG kaydı ayrı bir karede yapılır. Araç üretimi, veri yükleme ve Vulkan başlatma kare süresine dahil değildir. Arka planda derleme ve başka testler de çalıştığından özellikle kurulum süreleri değişebilir.

İlk kamera turu günlüklerinde `materials` etiketi birleştirilen alt ağ sayısını gösteriyordu. Sonraki sürüm bu etikette malzeme tablosunun boyutunu veriyor. LOD3 toplu sahnesinde 849 alt ağ ve 1.244 malzeme kaydı bulunuyor. Hareketli parça desteği eklendikten sonra aynı sabit sahnenin PNG çıktısı öncekiyle bayt düzeyinde eşleşti.

### Her seferinde tek araç

1280 × 720, 4× MSAA, LOD1, araç başına 240 kare. Tabloda süreler ms, geometri belleği MiB cinsinden. Kurulum sütunu yalnız araç üretimi ve geometriyi tek tampon için birleştirmeyi kapsar. Yükleme sütunu ara tamponlar, GPU aktarımı ve ilk beklemeyi ölçer.

| Tasarım | Üçgen | Kurulum | Bellek | Yükleme | p50 | p99 | En uzun |
|---|---:|---:|---:|---:|---:|---:|---:|
| Kama hiper spor | 489961 | 1212,8 | 16,54 | 8,31 | 0,230 | 0,368 | 0,422 |
| Büyük GT | 510806 | 1172,3 | 17,31 | 6,69 | 0,260 | 0,486 | 0,577 |
| Spor sedan | 570088 | 1192,8 | 19,04 | 7,65 | 0,273 | 0,790 | 0,855 |
| Uzun burunlu klasik | 290499 | 476,9 | 10,16 | 5,19 | 0,205 | 0,317 | 0,342 |
| İtalyan GT | 493855 | 1112,5 | 16,86 | 6,50 | 0,246 | 0,434 | 0,536 |
| Klasik muscle | 506032 | 1042,4 | 16,45 | 7,02 | 0,255 | 0,460 | 0,480 |
| Ralli sedanı | 600425 | 1322,1 | 20,59 | 9,30 | 0,256 | 0,384 | 0,477 |
| Hafif rotor motorlu coupé | 479484 | 978,8 | 16,30 | 7,69 | 0,240 | 0,423 | 0,513 |
| 80'ler köşeli wagon | 474437 | 960,2 | 16,32 | 6,82 | 0,235 | 0,366 | 0,457 |
| Köşeli arazi | 548322 | 1193,6 | 17,88 | 7,02 | 0,276 | 0,467 | 0,541 |
| Kısa arazi | 471186 | 802,9 | 15,78 | 5,94 | 0,239 | 0,427 | 0,542 |
| Önden motorlu modern spor | 516829 | 1364,6 | 17,25 | 7,56 | 0,238 | 0,442 | 0,600 |

[Ham günlükteki](vulkan.txt) 2.880 karenin tamamı 16,67 ms'nin altında kaldı. En uzun kare 0,855 ms sürdü.

| İlk Vulkan stüdyosu | Güncel Vulkan stüdyosu |
|---|---|
| ![İlk Vulkan stüdyosu](vk-kama_spor.png) | ![Dört örnekli kenar yumuşatma, zemin ve yeni yansımalar](vk7.png) |

### Aynı sahnede 12 araç

![12 sınıf, tek kamera ve Vulkan geçişi](fleet2.png)

[Son koşuda](fleet.txt) 12 sabit araç aynı anda görünür. 1920 × 1080 çözünürlükte, 4× MSAA açıkken, her ayrıntı düzeyinde 24 ısınma karesinin ardından dönen kamerayla 360 kare ölçüldü. Süreler ms, bellek MiB cinsindendir. Bellek sütunu yalnız köşe ve indeks tamponlarını kapsar.

| Düzey | Üçgen | Bellek | Kurulum | Yükleme | p50 | p95 | p99 | En uzun | 16,67 ms üzeri |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| [LOD2](fleet2.png) | 2.918.185 | 101,26 | 7.103,18 | 32,14 | 0,835 | 0,899 | 1,007 | 1,078 | 0/360 |
| [LOD3](fleet3.png) | 2.455.127 | 89,32 | 7.800,61 | 29,47 | 0,739 | 0,951 | 1,081 | 1,198 | 0/360 |

İlk karşılaştırmada kamera, araçlar ve çizim komutları sabit tutuldu. [İşlemcinin erişebildiği tamponlarda](host-memory.txt) LOD2 ortanca kare süresi 23,162 ms, p99 30,130 ms ve 16,67 ms'yi aşan kare sayısı 360 idi. [Aynı veriyi ekran kartının yerel belleğine taşıyınca](device-memory.txt) ortanca 0,876 ms, p99 1,107 ms ve aşım sayısı 0 oldu. İki LOD2 görüntüsünün SHA-256 değeri aynıydı (`0F1374A7A5CE167AC501FA91FF08971425F252DEDEEA2990BD8A98FD13B30E47`).

Bu karşılaştırmadan sonra kamera geri çekildi ve LOD3'te kaput ile tampon yansımalarını bozan sadeleştirme azaltıldı. Bunun maliyeti daha fazla üçgen ve bellek oldu. LOD3'ün en yavaş kareleri artık LOD2'den biraz daha uzun sürüyor. Kurulum ve yükleme tek kare bütçesinin üzerinde. Hazır araçların ekransız çizim süresi açık dünyada kesintisiz araç yüklemeyi veya ekrana sunum hızını kanıtlamaz.

## Parçalanma ve oyuna bağlama

![Editörün parça ve kırık cam görünümü](damage.png)

[12 tasarımın hasar sonuçları](refdamage.txt) ve [20 gövde/stil denemesi](damage6.txt) farklı test kümeleridir. LOD1 üzerinde 12 örnekte araç başına 20–26 parça, 43–49 dışbükey çarpışma gövdesi ve 4–8 cam üretildi. En büyük çarpışma gövdesi sapması 15,5 mm. Kütleler ve kopma eşikleri başlangıç değerleridir. Gerçek bir çarpışmayla kalibre edilmedi.

**Yükleme sırasında** aynı tarif ve ayrıntı düzeyi için geometri, hasar grupları ve istenirse kırık camı önceden üretin. Çalışan örnekler `tools/damagetest.cpp` ve `sample/vulkan_sample.cpp` içinde. Her fizik nesnesinin kendi bağlantı ve cam durumu olmalı.

```cpp
vg::GenOptions options;
options.runtimeBody = true;
options.lod = 1;
auto mesh = vg::assemble(*kit, spec, options);
auto pieces = vg::buildDamage(mesh);
auto panes = vg::prepareGlass(mesh);
vg::DamageState joints(pieces);
vg::GlassState glass(panes);
```

**Fizik adımında** her bağlantının çözücüden gelen toplam tepki itkisinin büyüklüğünü N·s ve adım süresini saniye cinsinden bir kez iletin. Aynı darbenin toplamını her cıvataya uygulamak eşiği yapay biçimde aşar.

```cpp
auto event = joints.applyImpulse(pieceIndex, jointIndex, impulseNs, dt);
if (event != vg::BreakEvent::Unchanged) {
    // Oyun motorundaki bu bağlantıyı kaldır.
}
if (event == vg::BreakEvent::Detached) {
    // Son bağlantı da koptu. Alt parçalar kendi taşıyıcısına bağlı kalır.
}
if (const auto* broken = glass.breakPane(paneIndex)) {
    // Bu örnekte sağlam camı gizle ve önceden yüklenmiş kırıkları etkinleştir.
}
```

Hazır cam geometrisi aynı tarifi kullanan araçlarda paylaşılır. `breakPane` her cam için bir kez sonuç verir. Aynı anda başka araçların camı sağlam kalır. Hazırlama 44–119 ms, hasar gövdelerini kurma 228–500 ms sürdü. Günlükteki mikrosaniyelik ölçüm yalnız durum sıfırlama ve işaretlemeyi kapsar. Çizim, GPU yüklemesi ve fizik nesnesi oluşturma buna dahil değildir. İsabet yerine özgü kırık gerekiyorsa `shatterPane` kullanılır. Bu koşudaki en uzun tek cam üretimi 28 ms, önceki eşzamanlı testlerde daha uzun süreler de görüldü.

### Vulkan ile kopma anı

| Sağ ön kapı sağlam | Aynı kamera, kopmadan yaklaşık 0,21 saniye sonra |
|---|---|
| ![Sağ ön kapı ve yan cam](intact.png) | ![Kopan kapı, ayna ve cam kırıkları](impact.png) |

[`sample/impact_test.h`](../../sample/impact_test.h) geometriyi birleştirmeden önce sağ ön kapıyı, ona bağlı parçaları ve yan camın üçgenlerini ayırır. Kapıdaki boyalı sac, camın baskılı kenarı ve saydam kısımlar kendi malzemelerini korur. Kırıklar başta yüklenir. Kapının son bağlantısı koptuğunda ayna kapıyla birlikte hareket eder. Cam kırıldığı anda sağlam yüzey gizlenir. Her kırık kendi kütle merkezi çevresinde döner. Değişen konum ve yön için GPU'ya adım başına parça başına 48 bayt gönderilir.

240 karelik her koşu 60 adımlık dört tekrardan oluşur. 120 Hz fizik adımında ilk 20 adım sağlam geçer. 21. adımda her bağlantıya kendi kopma eşiğinin %125'ine karşılık gelen bir test itkisi uygulanır. Kırılma, görünürlük, dönüşümler, komut kaydı ve GPU'nun işi bitirmesi kare süresine dahildir. Görsel için sonradan alınan kare ölçüme girmez. Spor sedanda üç bağlantı, kapı, ayna ve önceden hazırlanmış 124 kırık var.

[12 profilin Vulkan kaydı](impact.txt) tek seferde bir araçla, 1280 × 720, LOD1 ve 4× MSAA kullanılarak alındı. Başta spor sedan için bir sağlam kontrol koşusu var. Hasar koşularında araç başına 72–317 kırık, 3.600–15.360 bayt dönüşüm verisi ve dört kopma anı vardı. 48 kopma karesinin en uzunu köşeli arazide 0,425 ms sürdü. Profillerin p99 süreleri 0,327–0,497 ms arasındaydı. **2.880 karenin birinde 16,67 ms aşıldı.** Klasik muscle örneğinde bir kare 87,272 ms sürdü. Aynı araçta en uzun kopma karesi 0,346 ms idi. İlk ölçüm bu sıçramanın nedenini belirlemedi.

[Aynı klasik muscle aracıyla 14.400 karelik tekrar](impact-long.txt) 240 kopma anı içerdi. Ortanca 0,298 ms, p99 0,404 ms, en uzun kopma karesi 0,882 ms, en uzun kare 2,703 ms oldu. İki koşunun hasar görüntüleri bayt düzeyinde eşleşti. 16,67 ms aşılırsa komut hazırlama, kuyruğa gönderme ve tamamlanmayı bekleme süreleri ayrı kaydediliyor. Uzun denemede sıçrama tekrarlanmadığı için ilk koşudaki 87,272 ms'nin nedeni hâlâ açık.

İlk hız ve açısal hızlar bu test için sabit kurallarla atanıyor. Serbest uçuş yerçekimiyle en fazla saniyenin üçte biri kadar sürüyor. Bir sonraki tekrar için araç sıfırlanıyor. Bu ölçümde çarpışma çözücüsü, zemin teması, araç gövdesinin geri tepmesi, sac ezilmesi, lastik fiziği, trafik, çevre ve ses yok. Oyunda hızlar ve bağlantı tepkileri fizik motorundan gelmeli. Tekerlekler ve diğer hareketli paneller için de `VehicleMesh::parts` ve `wheels` içindeki dönüşümler korunmalı.

## Editörün kare süreleri

[240 karelik sürükleme testi](editor.txt) 1600 × 900 boyutunda arayüz açıkken kaput yüksekliği ve dingil mesafesini değiştiriyor. 60 Hz hedefli zamanlayıcı dahil p95 17,3 ms, p99 21,70 ms, en uzun kare 25,0 ms. 7 kare 20 ms'yi geçti. Zamanlayıcı beklemesi hariç uygulama işinin p99 değeri 11,88 ms ve en uzun süresi 16,06 ms. 138 ara model gösterildi. İsteğin arka planda işlenmek üzere gönderilmesinden modelin ana iş parçacığına alınmasına kadar ortalama 46 ms, p95 54 ms ölçüldü. Bu sonuç fiziksel ekran gecikmesini içermez. Sürgü bırakıldıktan sonra tam ayrıntıya geçiş 1.472 ms sürdü. **Editörde takılmasız kullanım hedefi henüz karşılanmadı.**

[Bir önceki koşuda](editor-before-priority.txt) 38 kare 20 ms'yi geçmişti. İki koşu arasında editörün giriş önceliği, isteğe bağlı istatistik işinin önceliği, OpenGL tampon güncellemeleri ve LOD3 panel örneklemesi değişti. Önceki koşuda 163 ara model gösterildi ve tam ayrıntıya geçiş 1.413 ms sürdü. Bu iki ölçüm her değişikliğin tek başına etkisini ayırmıyor.

## Yeniden çalıştırma

Windows, MSVC, CMake ve Vulkan geliştirme dosyalarıyla proje kökünde çalıştırın. SPIR-V başlığı depoya dahil. Gölgelendirici kaynakları değişirse `python sample/compile_shaders.py` ile yeniden üretilebilir.

```powershell
cmake -S . -B build -DVG_BUILD_VULKAN_SAMPLE=ON -DVG_BUILD_KIT_TOOLS=ON -DBUILD_TESTING=ON
cmake --build build --config Release --target AracStudyosu roadtest classtest damagetest lamptest isect_kit vulkan_sample
./tools/validate_designs.ps1
```

Yalnız Vulkan sahneleri için `./tools/validate_designs.ps1 -VulkanOnly` çalışır. Sonuçlar `build/verification` altına yazılır. Tek örnekler için aşağıdaki komutlar kullanılabilir.

```powershell
./AracStudyosu.exe --design 9
./AracStudyosu.exe --seed 1903024754
./AracStudyosu.exe --design 14 --explode 0.5 --noui --shot build/damage.png
./build/Release/roadtest.exe valtorre.vkit --recipes
./build/Release/roadtest.exe valtorre.vkit 360 build/replay.csv replay 2 987654321
./build/Release/roadtest.exe valtorre.vkit 400 build/random.csv new 2 1234
./build/Release/roadtest.exe valtorre.vkit 100 build/distant.csv new 3 1234
./build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/kama_spor.vveh build/kama.png 1 240
./build/Release/vulkan_sample.exe valtorre.vkit fleet build/fleet.png 3 360
./build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/spor_sedan.vveh build/intact.png 1 240 24 intact
./build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/spor_sedan.vveh build/impact.png 1 240 24 impact
./build/Release/vulkan_sample.exe valtorre.vkit docs/qa/recipes/klasik_muscle.vveh build/long.png 1 14400 24 impact
```

Eski sürümü doğrulamak için ayrı bir `82a5790` kaynak kopyasında `vehgen` derlenir. Güncel `tools/roadtest.cpp` ve `tools/legacy_random.inc` bu kopyanın `tools` klasörüne eklenir. `roadtest.cpp` eski `vehgen` ile ve `VG_BASELINE` derleyici tanımıyla bağlanır. `old` modunda LOD2 ile 1.400 araç için 1234, 360 araç için 987654321 başlangıç tohumu kullanılır. Güncel testte `replay` eski seçim akışını yeni geometriye uygular. `new` aynı başlangıç tohumu dizisiyle yeni tarifler üretir.
