# Oran sınırları ve gövde üretimi

Bu belge, gövde üreticisinin (`tools/blender_gen/`) hangi oranlarla çalıştığını ve neden çirkin bir gövde üretemeyeceğini anlatır.

## Referanslar nasıl kullanıldı

`örnek arabalar/` klasöründeki modellerden hiçbir geometri kopyalanmadı. Modeller yalnızca ölçüldü: tekerlek merkezleri ve lastik çapı, toplam boy, aks mesafesi, çıkıntılar, yükseklik, genişlik, bel çizgisi, kaput ve bagaj yüksekliği, cam yatıklığı. Bütün ölçüler lastik çapına (D) bölündü. Böylece oranlar ölçekten bağımsız hâle geldi.

| Araç tipi | L/D | WB/D | Ön çıkıntı / L | Arka çıkıntı / L | H/D | Bel / H | Kaput@aks / D | Güverte@aks / D |
|---|---|---|---|---|---|---|---|---|
| Sedan | 7,86 | 4,43 | 0,207 | 0,229 | 2,21 | 0,687 | 1,47 | 1,99 |
| Coupe A | 7,38 | 4,36 | 0,197 | 0,213 | 1,98 | 0,676 | 1,36 | 1,59 |
| Coupe B | 7,18 | 4,19 | 0,198 | 0,219 | 1,91 | 0,715 | 1,35 | 1,74 |
| SUV | 6,24 | 3,48 | 0,214 | 0,229 | 2,44 | 0,632 | 2,27 | 1,53 |
| Arazi | 5,71 | 3,50 | 0,173 | 0,213 | 2,27 | 0,755 | 1,53 | 1,14 |

Bu ölçümlerden her stil için bir pencere çıkarıldı: aks mesafesi, boy, çıkıntılar, yükseklik, genişlik, bel oranı, ön ve arka cam açısı, tavan yatıklığı ve tavan boyu. Pencereler `tools/blender_gen/proportions.py` içindeki `STYLE` tablosundadır.

## Kendini düzelten çözücü (`proportions.resolve`)

Çözücü bir tasarımı reddetmez. Her serbest değeri kendi penceresine sıkıştırır, ardından bağımlı değerleri yeniden türetir:

1. **Taban:** aks mesafesi, boy ve çıkıntılar pencereye girer. Çıkıntı, teker kemeri ile bir köşe yarıçapını taşıyamıyorsa uzatılır.
2. **Alt gövde:** marşpiyel, çamurluk taşması, bel girintisi ve alt dönüş yarıçapı sınırlanır.
3. **Bel ve kaput:** çamurluk, kemerin üstünde en az 7,5 cm sac bırakmak zorundadır. Gerekirse bel çizgisi yükseltilir. Kaput ön kenarı tamponun en az 30 cm üstünde ve belin altında kalır.
4. **Kabin:** ön cam tabanı ön akstan geriye ölçülür. Ön cam açısından tavan ön kenarı hesaplanır. Arka taraf kuyruktan öne doğru çözülür. Güverte boyu stile bağlı bir sabittir (sedan uzun, hatchback/SUV neredeyse sıfır). Ardından arka cam açısı ile tavan boyu birbirine göre, ikisi de kendi penceresi içinde kalacak şekilde ayarlanır. Bu yüzden SUV'un tavanı her zaman kuyruğa kadar uzanır, sedanın bagajı her zaman vardır.
5. **Uçlar:** burun ve kuyruk köşe yarıçapları, yatıklık ve kavis, çıkıntıya sığmazsa orantılı olarak küçülür.

## Yüzey neden pürüzsüz ve kapalı

- **Tek parça analitik yüzey.** Gövde dört haritadan oluşur: yan, üst, ön, arka (`body_surface.py`). Her harita smoothstep, eliptik dönüş ve yumuşak min/max fonksiyonlarıyla tanımlıdır. Bu yüzden yüzey her yerde C1 süreklidir.
- **Ortak dikişler.** Komşu iki harita, aralarındaki dikişin 3B noktalarını birebir paylaşır. Kaynak sonrası açık kenar kalmaz: tek açık kenarlar teker kemerleri ve alt kenardır.
- **Kısıtlı Delaunay ağı (`chart_mesher.py`).** Cam kenarları, kapı ve kaput çizgileri, panel boşlukları üçgenlemede kısıt kenarıdır. Hiçbir üçgen bir çizgiyi kesmez, bu yüzden çizgiler tırtıklı değil düzgün eğri olarak çıkar.
- **Eğriliğe göre sıklaşan örnekleme.** Omuz, bel ve tavan kenarı gibi dar kıvrımlarda nokta aralığı 5 mm'ye iner, düz yüzeylerde 30 mm'ye çıkar. Satırlar dikişlerle hizalıdır, bu da yansımalarda testere dişini önler.
- **Kesit yay boyuna göre örneklenir.** Kesit eğrisi eşit parametre adımlarıyla değil eşit yay boyuyla örneklenir. Önceden dar kıvrımda 1,8 mm'lik bir parametre adımı 9 mm yüksekliğe denk geliyordu; bel çizgisinde görülen dişlerin asıl nedeni buydu.
- **Üçgenleme bükülmüş bir düzlemde yapılır.** Üst haritanın ağı, bel çizgisini düz tutan bir düzlemde kurulur (`chart_mesher.warp`), sonra gerçek yüzeye taşınır. Böylece satırlar bel çizgisine paralel kalır ve çizgi boyunca üçgenler eğilip bükülmez. Taşınan her nokta yüzeyin tam üstündedir.
- **Normaller yüzey fonksiyonundan.** Her köşenin normali üçgenlerden ortalanmaz, analitik yüzeyin kendi türevinden hesaplanır ve `<gövde>.nrm` dosyasıyla kütüphaneye gider. Kıvrımlarda gölgelendirme bu yüzden üçgen kenarlarını göstermez.
- **Cam, gövdeye gerçek bir yayla oturur.** Yan camın ve arka camın dibinde cam ile gövde arasındaki dönüş, en az 15 mm yarıçaplı bir daire yayıdır. Ön yüz ve yan duvar ayrı ayrı yayla birleşir, sonra yumuşak min ile tek çizgiye bağlanır. Eski 2–4 mm'lik dönüş dar ayarlarda kırıklık gibi görünüyordu.
- **Arka cam kuyruğu dolanırken yan duvarı kesmez.** Arka camın dibi, yan duvarın çizgisinden bir pay içeride tutulur (`_bk_foot`, düzgünleştirilmiş tablo). Hatchback ve SUV'larda cam daha geniştir ama arka köşeyi geçmez.
- **Gerçek sac kalınlığı.** Her panel 10 mm kalınlık alır, kenarları Panel_Gap malzemesiyle kapanır. Her panel boşluğunun arkasında 16 mm'lik bir iç flanş vardır (kenarı eş-mesafe çizgisinden kesildiği için düzgün). Kaput ile tampon arasındaki 4,5 mm'lik boşluktan kabin ya da zemin görünmez.
- **Kaput ve burun.** Kaput çizgisi dışbükeydir; omuz ve burun, dönüşte yan yüzeye teğet bağlanır. Burun ön yüzü hafifçe şişer, kaput ortası kubbelidir. Böylece burun hiçbir gövdede içe çökük ("ezik") görünmez.
- **Tek parça bagaj kapağı.** Hatchback ve SUV'larda bagaj kapağı arka camı da taşır ve arka yüzden tampona kadar iner. Camın dibinden arkada kalan her şey kapağa aittir; gövdede ince sac şerit kalmaz. Kapağın çevresi yuvarlatılmış bir çerçevedir.
- **Simetri.** Sol yarı üretilir ve aynalanır. Orta çizgideki noktalar birebir kaynaklanır.

## Cam, panel ve boşluk çizgileri (`body_features.py`)

Bütün çizgiler, yüzeyin kendi parçalarından türetilen mesafe alanlarının eş-değer eğrileridir. Örnekler: ön cam = cam düzlemi ile tavan, yan duvar ve kaput arasındaki bölge; yan cam = bel çizgisi ile tavan rayı arası. Alanlar gradyanla normalize edildiği için verilen paylar gerçek yüzey mesafesidir:

| Pay | Değer |
|---|---|
| Ön cam üst kenarı | 4,5 cm |
| A sütunu (yarı genişlik) | 5 cm |
| Yan cam üstü (tavan rayı) | 3 cm |
| Seramik siyah bant | 3 cm |
| Panel boşluğu | 4,5 mm |
| Kaput yan kenarı (omuzdan içeri) | 6 cm |
| Kaput ön kenarı | 3,5 cm |

Bu sayede pencere, sütun ve çizgi genişlikleri her araçta ve her oranda aynı kalır.

## Modül yuvaları (`body_builder.compute_bays`)

Far, ızgara, tampon, stop, spoyler ve ayna modülleri gövdeye 5x5'lik bir yuva yaması üzerinden oturur. Motor bu yamayı Catmull-Rom ile ara değerler. Tam genişlikteki arka şerit ve tampon yamaları köşede gövdenin dönüşünü izleyemiyor, sacın 2–3 cm altına iniyordu. Bu yüzden düğümler gerçek yüzeye en küçük kareler ile oturtulur, ardından ara değerli yamanın her yerde sacın üstünde kalmasını sağlayacak kadar normalleri boyunca kaldırılır:

| Yuva | Pay |
|---|---|
| Far, stop, ızgara, tampon | 0,8 mm |
| Spoyler | 4 mm (kaba üçgenleri, tavanı büken sürgülerde bile tavanın üstünde kalsın diye) |

Ayna yuvası, ön yan camın ön köşesinde, bel çizgisinin üstünde dikey bir düzlemdir; omuz kıvrımına bükülmez. Ayna kapağı 15–20 cm genişliğinde, kapıya bir ya da iki ayakla bağlıdır. Kapı kolu gövdenin kendi yüzeyinden çıkarılır: yüzeyin normali boyunca 1,2 mm dışarıda duran gömme bir kabarıklık, kapıyla birlikte açılır.

Far ve ızgara modülü yoktur: ikisi de araç kurulurken burun sacına kesilir (README, "Far ve ızgara araca nasıl takılıyor"). Bu yüzden kütüphane kurulurken far ve ızgara yuvasının çevresi (±6 cm) LOD1 ve LOD2'de sadeleştirilmez; sadeleştirilmiş sac kesilince iğne üçgenler çıkıyordu.

## Ölçüm (9 gövde)

Son kütüphanede, `JOBS=5 sh tools/kontrol.sh valtorre.vkit 6` ile:

| Test | Sonuç |
|---|---|
| `fittest`: 13 far şablonu, rastgele farlar ve 18 ızgara, 5 sürgü ayarı, LOD0 ve LOD1 | 2826 araç, 0 hata |
| `sweep 6`: bütün sürgüler tek tek, birlikte, rastgele (LOD1) | 675 durum, 0 hata |
| `sweep 2 2` (CI, LOD2) | 639 durum, 0 hata |
| `isect_kit`: lastik–gövde, jant–kaliper (12 jant) | 0 / 0 |
| `isect_kit`: dışarıdan görünen gövde–gövde kesişme (fabrika, en üst, en alt) | 130–538 (bilerek gömülen parçalar) |
| `audit`: dışarıdan görünen kesişme kümesi (gövde başına) | 7–38 |
| `normcheck`: 25°'den fazla sapan köşe, LOD0 | %0,05–0,24 |

Ayrıntı: [olcum.md](olcum.md).

Önceki sürümde bu tabloda yazan "isect_kit dışarıdan görünen 0 / 0" değeri ölçülmemişti (`kontrol.sh` o zaman `--visible` ile çalışmıyordu). Yukarıdaki değerler gerçek ölçümdür. Görünen gövde–gövde kesişmelerinin hemen hepsi bilerek gömülmüş parçalardır: far ve stop camının içindeki LED'ler, aynadaki sinyal, koltuk dikişleri, egzoz ucu.

Önceki tabloda yazan "taramada 41 hata" artık yok. Lamba yuvalarındaki katlanmalar, far ve stop modülleri yerine farın sacta kesilmesiyle gitti. Tavan spoyleri 4 mm payla oturuyor. Son iki hata da (Gemma'da kapı pervazı ile far yuvası, Solenne'de halı ile arka lastik) kilitli far bölgesi ve halının daha geniş payıyla kapandı.
