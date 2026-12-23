# Ön ve arka farlarda çeşitlilik ve gerçekçilik

Rastgele üretilen araçlar artık farlarını 17 hazır şablondan, stoplarını 17 sabit tasarımdan seçmiyor. Ön far araca göre tasarlanıyor, stop 224 üretilen tasarımdan aracın sınıfına uyan bir aileden geliyor. Tarif büyümedi: far atölyedeki gibi `.vfar` olarak (yaklaşık 220 bayt), stop tek bayt olarak saklanıyor.

![Altı rastgele aracın ön farı](on_farlar.png)

![Aynı altı aracın stopu](arka_araclar.png)

## Ön far: dönemine göre kurulan far (`designLamp`, `core/vk_lamp.cpp`)

Her far, gerçek farların o dönemde kurulduğu yollardan biriyle kurulur:

| Dönem | Yapı |
|---|---|
| 90'lar | Büyük kısa far çanağı, uzun far çanağı onun 1/φ'si, köşede sinyal hücresi |
| 2000'ler | Işık halkalı projektör, yanında reflektör, LED kaş ya da alt çizgi, sıralı sinyal çipleri |
| LED dönemi | Bi-LED projektör ve lens kenarını dolaşan ışık kılavuzu; ya da projektör sırası ve üst kenarda kristal LED'ler; ya da matris hücre sırası, matris uzun far ve ışık bıçakları; ya da ince imza çizgisi ile altta ayrı ana far; modern yuvarlak far |
| Gelecek / hiper | Çok ince çizgi, ok ve iki kat biçimleri, matris |

Gövde tipi de seçimi değiştirir: spor araç daha çok sarar (sweep), SUV, minibüs ve pikapta köşeli, dikey ve iki katlı farlar çıkar. Gerçek ölçüler önceki gibi kalıyor (projektör merceği 40–80 mm, çanak en çok 178 mm çap).

**Altın oran:** farın boyu / yüksekliği döneme göre φ² ile φ⁴ arasında; dış uç iç ucun 1/φ'si; ana optiğin merkezi boyun 1/φ² ya da 1/φ noktasında; ikinci optik ilkinin 1/φ'si ve iki optik bu iki noktaya 2 mm boşlukla sığacak boyda. Hiçbir gerçek aracın farı kopyalanmadı; çizgi ve yerleşim tohumdan geliyor.

**İç maske.** Gerçek farlarda camın birkaç santim arkasında, optiklerin içinden geçtiği şekilli bir panel olur. Şimdi her farda var: camdan 3–5 cm geride, kasanın içinde, arkaya uzanan her parçanın çevresinde 3 mm açıklıkla kesilen ve açıklıklarında saten metal kenarı olan kapalı bir parça. Açıklıklar parçaların kendi üçgenlerinden hesaplanıyor (mesafe alanı, marching squares, kısıtlı Delaunay), bu yüzden maske hiçbir parçaya değemiyor. Rengi farın iç kaplamasına göre: metalik gri, parlak siyah, koyu krom ya da fırçalanmış titanyum.

![İç maske: önce (kasanın dibi siyah) ve şimdi](ic_maske_once_sonra.png)

**Yuvaya oturma.** Far yuvaya takılırken dikeyde 1,75 katına kadar uzatılabiliyordu; bu, yuvarlak projektörleri oval yapıyor ve çizilen oranı bozuyordu. Artık dikey uzatma, farın kaportanın köşesinde sarılmasının gerektirdiği kadarla (yay boyu / önden görünen genişlik) sınırlı. 40 rastgele araçta montajların yarısı bu sınıra dayandı, yani önceki sürümde bunlar daha fazla uzatılıyordu.

## Arka stop: 8 aile × 28 çeşit (`core/vk_taillamp.cpp`)

![Sekiz aile aynı araçta](stop_aileleri.png)

Sırayla: ışık kılavuzu, 3B kanatlar, boydan bant, krom klasik, yuvarlak retro, füme spor, dikey, piksel matris.

Yeni iki gerçek eleman eklendi: **ışık kılavuzu** (tepsinin üstünde havada duran yuvarlak akrilik çubuk; kontur, C, L ya da kapalı halka) ve **3B kanat** (tepsiden yükselen, eğik ya da dik ince bıçaklar). Piksel matris küçük LED kubbelerinden oluşuyor; küçük LED'ler artık daha az kenarla çiziliyor.

**Altın oran:** stopun eni / yüksekliği φ² ya da φ³ civarı; iç uç dış ucun 1/φ'si; kırılma noktaları ve geri vites, sinyal, fren bölgelerinin sınırları enin 1/φ² ve 1/φ noktasında; fren bölgesi sinyal bölgesinin φ katı; iç içe yuvarlak stoplar 1/φ oranında küçülüyor. Her eleman metre cinsinden çiziliyor ve cam kenarından, ışık kılavuzundan ve komşusundan %30 payla uzak tutuluyor; araç stopa daha dar bir alan verse bile sığıyor. Her stopta arka lamba, fren, sinyal ve geri vites var.

Rastgele araç, sınıfına uyan aileden seçiyor (hiper: füme spor, kanat, kılavuz, piksel; pikap ve minibüs: dikey; klasikler: krom ve yuvarlak...). Editörde **Parçalar → Arka Yüz** altında sabit stoplardan sonra aile düğmeleri ve **Çeşit** sürgüsü var.

## Eski stoplarda bulunan ve düzeltilen hatalar

Yeni `tools/tailtest` her stopun camını, tepsisini, çerçevesini ve içindeki her ışığı birbirine karşı ölçüyor. İlk çalıştırmada 17 sabit stopun 3 gövdedeki 51 denemesinden 41'inde parça kesişmesi çıktı. Nedenleri:

- Cam ve tepsi merkeze tek bir yelpazeyle doldurulmuştu. Köşeye saran stopta bu üçgenler 20 cm'yi geçiyor, kirişleri ışıkların içinden geçiyordu. Şimdi düzgün bir kısıtlı Delaunay ağı var ve kaportanın köşesinde uzayan her kenar kaportanın üstünde ikiye bölünüyor (en çok 15 mm × LOD katsayısı).
- Cam kenarda 2 mm'de başlıyor, içindeki metalize çerçeve 5,6 mm'ye çıkıyordu: cam çerçevenin içinden geçiyordu. Cam artık çerçevenin üstünden başlıyor.
- Yan yana duran bölmelerin çerçeveleri üst üste biniyordu; şimdi her çerçeve aradaki boşluğun yarısına kadar uzanıyor. Boydan bantta sol ve sağ bant ortada iç içeydi.

Aynı 3 gövdede sabit stoplarda kesişen deneme 51'de 41'den 11'e indi.

## Ölçümler (bu sürüm)

| Kontrol | Kapsam | Sonuç |
|---|---|---|
| `lamptest 40 1` | 17 şablon, 40 rastgele, 120 tasarlanmış far (4 dönem × 3 gövde × 10), 13 karışım | 190 farda kesişme 0, açık ya da manifold dışı kenar 0, kısa farsız far 0. Far kurulumu ort. 227 ms (aşağıda: iç maske hızlandı) |
| `tailtest` LOD0 | 241 stop × 11 tasarım = 2651 | 2599'u temiz, 52 denemede küçük kesişme (ayrıntı aşağıda). Eksik ışık 0 |
| `tailtest` LOD1 | aynı 2651 | 2564'ü temiz, 87'sinde küçük kesişme (önceki sürüm 209) |
| `roadtest --recipes` | 26 tasarım × 256 tohum | 0 hata; tasarım başına ayrı ön/arka paket sayısı 95–159 |
| `roadtest 150` LOD1 | 150 rastgele araç | sorunlu araç 0 (montaj, ışıklar, sac ezikleri), kurma p50 750 ms, p95 1064 ms (önce 847 / 1257) |
| `reptest` | 24 araç × 2 tur | aynı tarif aynı araç, fark 0 |
| `fittest` LOD1 | 335 araç (gövde 3) | takılamayan 0, kesişen 0 |
| CTest | 8 test | 8'i geçti |

Windows exe bu bulut makinede mingw ile çapraz derlendi; gerçek bir Windows bilgisayarda ve ekran kartında açılarak denenmedi. Görüntüler Linux'ta yazılımla çizildi (llvmpipe).

## İkinci tur: kalan işler (2026-12-23)

**Stop kesişmeleri 156'dan 52'ye.** İlk turda kalanların kaportanın yüzey kılavuzundan geldiğini yazmıştım; bu yanlıştı. Asıl neden stopun kaportaya yükseklik (y) ile çizilmesiydi. Arka yüz geriye yattığı ya da üstte bir dudak çıkıntısı olduğu yerde, kolonda y yukarı çıkarken geri dönüyor; aynı y iki farklı yere düşünce katmanlar birbirine katlanıyordu (ölçülen "4 mm derinlik sıçraması" buydu). Şimdi:

- Stop, her kolonda kaportanın üstünden ölçülen mesafeyle çiziliyor. Bu değer hiç geri dönmüyor ve stop paneldeki gerçek boyuyla çıkıyor. Ölçünün başlangıcı tamponun 2 cm üstü, böylece tampon üstündeki düz çıkıntı yükseklik sayılmıyor.
- Stopun üst kenarı, kapladığı her kolonda kaportanın yukarı (bagaj kapağına) ya da aşağı (arka dudağın altına) dönmeye başladığı yerin 6 mm altında kalıyor. 7 numaralı gövdede hatalı deneme 40'tan 1'e indi.
- Kesişen ışık şeritleri: şeritlerin köşeleri, iç kenarı katlanmayacak yarıçapla yuvarlanıyor. Daha önce çizilmiş bir şeride değen şerit ondan önce bitiyor; tek kalan bir ışık işlevi asla silinmiyor. "Köşeli ikizler"deki halkalar artık gerçekten kapalı halka. "C formu" 11 tasarımın hepsinde, "Yatık Y" ve "Tek camda dörtlü" 10'unda temiz.
- Yuvarlak stoplar: halkanın ortasındaki lamba artık halkanın iç kenarından 1 mm içeride. Yan yana halkalar birbirine 1,5 mm'den fazla yaklaşmıyor. Bagaj boşluğunda kaydırılan bir halka, ortasındaki lambayla birlikte kayıyor (eskiden ayrı ayrı kayıp üst üste biniyordu). "Tek camda dörtlü"de hatalı deneme 9'dan 1'e indi (kalan: çerçeve kenarında 2 üçgen).

Kalan 52 denemenin hepsi küçük: 1–24 kesişen üçgen çifti. Türleri: aynı saydam camın kendi içinde ince üçgen binmesi (krom klasik ailesinde, gözle görülmez), çerçeve kenarının kromla 2–4 üçgende değmesi, ve tampon olmayan gövdelerde (0, 21) dikey ailenin köşeye sarılan ucunda ışıkla tepsinin birkaç üçgende değmesi.

![Stop yakın plan: 7 numaralı gövdede stoplar dudağın altında (üst), Yatık Y ve Köşeli ikizler (alt)](stop_yakin_2.png)

**İç maske artık stüdyo ışığında görünüyor.** Gerçek farlarda iç panel vakumla metal kaplanmış plastiktir: açık renkli ve saten. Gri ve titanyum maske açıldı, metalikliği azaldı. Böylece maske, karanlık stüdyoyu yansıtıp delik gibi görünmüyor, ışığı kendisi tutuyor. Parlak siyah ve koyu krom aynı kaldı.

![İç maske: önce (koyu gri) ve şimdi](ic_maske_renk.png)

**Far kurulumu 364 ms'den 227 ms'ye.** İç maskenin süresinin neredeyse tamamı, her ızgara noktasında maske kenarının bütün noktalarına uzaklık ölçmekti (maske başına ort. 122 ms). Şimdi kenara yakın noktalar kesin, uzak noktalar tarama satırıyla hesaplanıyor; maske başına yaklaşık 6 ms. 190 farda sonuç aynı: kesişme 0, açık kenar 0. Araç kurma süresi de düştü: p50 847'den 750 ms'ye.

## Üçüncü tur: titreşme, kaplama ve renk çeşitliliği (2026-12-23)

**Stop ile boya arasındaki titreşme (z-fighting) neredeyse sıfır.** Yeni `tools/lampz` her farı ve stopu 40 yönden 0,4 mm piksel çözünürlükle tarıyor. Farklı malzemeden iki opak yüzeyin 0,3 mm'den yakın üst üste durduğu alanı ölçüyor; kenar ve kesişme çizgilerini saymıyor. Önceki sürümde stopun tepsisi, çerçevesi ve kromu, kaportanın boyasına yer yer 0,3 mm'den fazla yaklaşıyordu: görüş başına ortalama 44,4 mm² titreşen alan. Stop, kaportayı 41 × 33 noktalık kaba bir ızgaradan okuyordu; bu ızgara gerçek boyalı yüzeyi ancak yaklaşık 1 mm doğrulukla izliyordu. Yapılanlar:

- Stopun bütün katmanları kaportadan 1,2 mm daha açıkta duruyor.
- Izgara düz hücreler yerine yumuşak bir yüzey olarak okunuyor (Catmull-Rom), köşede de boyayı izliyor.
- Pikabın kasa yanındaki stopu tavanın kıvrımına çıkmıyor.

Sonuç: görüş başına 0,08 mm² (60 araç, 408 far ve stop parçası). Ön farlarda ölçülebilir titreşme yok. Kalan küçük alanlar bagaj kapağı boşluğundaki koyu bant ile stop çerçevesi arasında.

**Stop kaplamaları.** Editörde **Stop kasası** (tasarımın, parlak siyah, krom, tabanca metali, karbon, gövde rengi) ve **Stop camı** (tasarımın, kırmızı, füme kırmızı, füme, şeffaf) seçimleri var; tarifte iki bayt. Işıklar her camda kendi renginde yanıyor. Rastgele araç bunları sınıfına göre seçiyor: spor araçlarda daha çok karbon ve füme, klasiklerde krom, iş araçlarında siyah. Üretilen 224 stopun her biri de kendi çeşidinden bir kaplamayla geliyor.

![Stop kaplamaları: karbon ve füme kırmızı, gövde rengi, krom ve şeffaf, tabanca metali ve füme](stop_kaplamalar.png)

**Ön far kaplamaları.** İç maskeye dört kaplama eklendi: **karbon** (dokulu), **bronz** (eloksal), **sedef beyaz** ve **gövde rengi**. Dış cama üç ton eklendi: **şeffaf**, **füme** ve **koyu füme**. Ton, `.vfar` dosyasında LED baytının üst yarısında saklanıyor; eski dosyalar şeffaf okunuyor. Tasarlanan farlar bunları döneme göre seçiyor: LED ve sonraki dönemde karbon ve gövde rengi, sporlarda füme cam.

![Aynı far: karbon, bronz, sedef ile füme cam, gövde rengi ile koyu füme cam](far_kaplamalar.png)

**Gerçek karbon dokusu.** Yeni ayrıntı deseni `DK_CARBON`: 2x2 twill örgü (11 mm'de dört demet). Her demet yuvarlak kesitli ve içinde lif çizgileri var. Atkı ve çözgü demetleri ışığı farklı açılarda yansıttığı için örgü görünüyor. Adında "Carbon" geçen her malzeme bu dokuyu alıyor; kit'teki karbon spoylerler de dahil. Önizleme ve .glb çıktısı aynı dokuyu kullanıyor, resim dosyası gerekmiyor.

![Karbon iç maske yakından](karbon_yakin.png)

## Ölçümler (üçüncü tur)

| Kontrol | Kapsam | Sonuç |
|---|---|---|
| `lampz` | 60 araç, 408 far/stop parçası, 40 görüş | titreşen alan görüş başına 0,08 mm² (0,3 mm altı), 0,15 mm² (0,5 mm altı); önce 44,4 mm² |
| `tailtest` LOD0 / LOD1 | 2651 | 47 / 70 hatalı (önce 52 / 87), eksik ışık 0 |
| `lamptest 40 1` | 190 far | kesişme 0, açık kenar 0, ort. 170 ms |
| `roadtest 150` LOD1 | 150 araç | sorunlu araç 0, p50 806 ms, p95 1086 ms |
| `roadtest --recipes`, `reptest`, CTest | | 6656 tarif 0 hata, tekrar farkı 0, 8/8 |

## Bilinen eksikler

- 2651 stop denemesinin 47'sinde küçük kesişme kalıyor (çoğu 2–6 üçgen çifti). En büyüğü "3B kanatlar 27"nin 0 numaralı gövdede kanatlarının ışık kılavuzuna değmesi. Ardından köşeye sarılan dikey stoplar geliyor; orada kaportanın haritası ölçüyü sıkıştırıyor.
- `gensweep` iki yeni stop parametresi yüzünden bir süre farklı rastgele araçlar çizdi ve farlarla ilgisi olmayan iki hata buldu: Ondina ve Strale gövdelerinin uç ayarlarında iç mekânın ön camın önünde sacın üstüne çıkması (85 ve 12 nokta). Stop parametreleri şekil değiştirmediği için taramadan çıkarıldı, tarama eski araçlara döndü ve temiz geçiyor. O iki gövde hatası gövde üreticisinde ayrıca düzeltilmeli; tarifleri çalışma notlarında.
- Windows exe gerçek bir PC'de ve ekran kartında denenmedi; görüntüler Linux'ta yazılımla çizildi.
