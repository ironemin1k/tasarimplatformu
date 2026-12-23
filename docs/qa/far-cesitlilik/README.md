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
| `lamptest 40 1` | 17 şablon, 40 rastgele, 120 tasarlanmış far (4 dönem × 3 gövde × 10), 13 karışım | 190 farda kesişme 0, açık ya da manifold dışı kenar 0, kısa farsız far 0. Tasarlanmış farlarda 122 iç parça sığmadığı için kondu (46 far). Far kurulumu ort. 295 ms (iç maskeyle; önce 185 ms) |
| `tailtest` LOD0 | 241 stop × 11 tasarım = 2651 | 2495'i temiz. Kalan 156 denemede (43 sabit, 113 üretilen) kesişen çiftler azar azar: çoğu tepsi–çerçeve ve tepsi–krom; büyük kısmı tasarım 3 ve 7'de, kaportanın kendi yüzey kılavuzunun kıvrıldığı yerde (aynı noktada 4 mm derinlik sıçraması ölçüldü). Eksik ışık 0 |
| `roadtest --recipes` | 26 tasarım × 256 tohum | 0 hata; tasarım başına ayrı ön/arka paket sayısı 95–159 |
| `roadtest 150` LOD1 | 150 rastgele araç | sorunlu araç 0 (montaj, ışıklar, sac ezikleri), kurma p50 847 ms, p95 1257 ms |
| `reptest` | 24 araç × 2 tur | aynı tarif aynı araç, fark 0 |
| `fittest` LOD1 | 29 araç, gövde 0 | takılamayan 0, kesişen 0 |
| CTest | 8 test | 8'i geçti |

Windows exe bu bulut makinede mingw ile çapraz derlendi; gerçek bir Windows bilgisayarda ve ekran kartında açılarak denenmedi. Görüntüler Linux'ta yazılımla çizildi (llvmpipe).

## Bilinen eksikler

- Kalan stop kesişmelerinin çoğu kaportanın arka yüzey kılavuzundan geliyor; düzeltmek için gövde üreticisinin o kılavuzu düzgün vermesi gerekiyor.
- "Yatık Y", "C formu" ve "Köşeli ikizler" sabit stoplarında ışık şeritleri tasarım gereği birbirine birleşiyor; test bunu kendi içinde kesişme olarak sayıyor.
- İç maske, stüdyo ışığında koyu metalik görünüyor; gece ve açık hava ışığında daha belirgin.
