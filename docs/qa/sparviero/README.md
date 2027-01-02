# Sparviero: D segmentinin spor sedanı

Adı atmaca: ormanın içinde alçaktan, dar yerden geçerek avlanan kuş. Arabada da o var: öne eğilmiş bir gaga, iki yana açılan kanat, sıkıştırılmış bir bel ve tek hamlede biten bir kuyruk.
Dört kapı, üç hacim, çift turbo V6, dört çeker. 4,69 m uzunluk, 2,86 m dingil arası, 1,42 m yükseklik, 1660 kg. Tarifi 130 bayt (`presets/sparviero.vveh`); çizimi `tools/yuzeyler/sparviero.txt`.

Görüntüler arabanın oyuna giden üçgenlerinden, stüdyonun **Gerçek ışık** kipiyle alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var. Dış görünüşlerde yaşanmışlık 0,22.

![Önden üç çeyrek](on.jpg)
![Arkadan üç çeyrek](arka.jpg)
![Yandan](yan.jpg)

| | |
|---|---|
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |
| ![Yukarıdan](ustten.jpg) | ![Her yeri açık](acik.jpg) |
| ![Far](far.jpg) | ![Stop](stop.jpg) |
| ![Jant](jant.jpg) | ![Kapının içi](kapi.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Yolcu tarafı](kabin2.jpg) |
| ![Saatler](saat.jpg) | ![Orta konsol](orta.jpg) |
| ![Koltuklar](kabin3.jpg) | ![Tavan](tavan.jpg) |
| ![Motor](motor.jpg) | ![Motor, öteki yandan](motor2.jpg) |
| ![Bagaj](bagaj.jpg) | ![Alacakaranlıkta, frende](gece.jpg) |

Çamurun kalınlığı var artık:

![Çamurlu, önden](camur.jpg)
![Çamurlu, arkadan](camur2.jpg)

Yarım önden 52 km/s'te çarpınca:

![Çarpmadan sonra](carpma.jpg)

Stüdyo Sparviero ile açılır; **Çamur** kaydırıcısı alttaki şeritte:

![Stüdyo](studyo.jpg)

## Tasarımın fikri

- **Oran.** Dingil arası teker çapının 4,15 katı, yükseklik uzunluğun 0,30'u; ön çıkıntı kısa, kabin arkaya yaslı. Garajdaki öteki sedanlardan böyle ayrılır: Albanella daha uzun ve alçak burunlu, Cigno beş metreyi geçen bir makam arabası.
- **Yüz.** Kaputun iki kırımı gagada buluşur, ızgara gaganın altından iki kanat gibi açılır. Far ızgaraya değmez; tek parça kristal, içinde merdiven gibi dizilmiş üç mercek ve tüy çizgisi.
- **Yan.** Tek omuz çizgisi farda doğar, kapıların üstünde derinleşir, stopun üstünde kuyruk dudağına akar. Kapının altında kepçe gibi oyulmuş bir pres var: önde hiçten başlar, arka tekerin önünde toplanır. Alt yarı bu yüzden artık boş bir düzlük değil.
- **Arka.** Stop, üst üste binen tüyler gibi beş ince ışık; bagaj kapağının çizgisi lambayı ikiye böler, dikiş lambanın içinden geçmez. Plaka katlanmış bir yuvada durur, tamponun altında dört egzoz ve kanatçıklı alt var.
- **Kabin.** Torpido kapıdan kapıya uzanan iki kanattır; ekran üstüne konmuş bir tablet değil, içine gömülüdür. Saatler gerçek borular gibi derindir. Tütün deri, antrasit döşeme, açık gözenekli ahşap.

## Dört fikir

Aynı gövdeye dört ayrı yüz çizildi, aynı açılardan karşılaştırıldı. İkincisi seçildi: ızgara gaganın altından açılan iki kanat gibi durur, uzaktan bile tek bakışta okunur. Sonra alt yanak boşlukları ince kanatçıklara döndü, kapının altına pres geldi.

![Dört yüz fikri](fikirler.jpg)

## Bu araba için modüle eklenenler

Hepsi modülde durur, sonraki arabalar da kullanır. Sözlerin tam anlatımı yanındaki dosyanın başındadır (`core/`).

| Yer | Eskiden | Şimdi | Sayfadaki sözü |
|---|---|---|---|
| Sac presleme | gövde yalnız büyük yüzeylerdi; kapının alt yarısı ve arka düz kalırdı | sacın içine alan ve çizgi basılır; derinliği, duvarı ve sönüşü çizilir, bütün kenar, lamba ve döşeme ona uyar | `pres` (`vk_hand_press.cpp`) |
| Tavan | düz bir kapak | tek parça kalıp döşeme; gömme güneşlik, okuma lambası (istenirse askı) | `tavan_kalip`, `golgelik`, `okuma`, `kanca` (`vk_hand_roof.cpp`) |
| Kapı döşemesi | üstüne çizilmiş çizgiler | içine el giren cep, şişe yeri, gömme kulp, kanatçıklı hava kanalı | `cep`, `kulpcuk`, `lamel` (`vk_hand_door.cpp`) |
| Direksiyon ve saatler | tek parça simit, düz kadran | baş parmak yerleri, dikişli iki deri, tuş panosu, kulakçık; boru içinde derin kadran | `direksiyon tarz=kanat`, `kadran kule=`, `dugme tarz=oyma` (`vk_hand_helm.cpp`) |
| Ekran | tek renk yüzey | harita, sürüş bilgisi ve klima sayfaları, her uzaklıkta keskin | `ekran sayfa=` (`vk_hand_page.cpp`) |
| Motor | sıralı ve eski motorlar | turboları iki kafanın arasında duran V6 | `motor tarz=vee` (`vk_hand_engine_vee.cpp`) |
| Bagaj ağzı | sacın kenarı açıkta biterdi | boyalı oluk, çepeçevre kauçuk fitil, kilit karşılığı olan eşik, kaz boynu menteşe, lamba | `bagaj_agzi` (`vk_hand_boot.cpp`) |
| Çamur | yalnız rengi vardı | kalınlığı olan kabuk, bütün arabalarda; stüdyoda **Çamur** kaydırıcısı | [yasanmislik.md](../../yasanmislik.md) |
| Açık kapı | döşemenin ucunda karanlık bir boşluk | döşemenin kenarı kapının sacına kadar kapanır; cam çerçevesi kendi malzemesini giyer | `kapi_kabuk … uc=`, `tavan … kapi=` |
| Kaynak yeri | tavan direğinin gövdeye bağlandığı yerde kıl gibi çizgi görünürdü | şerit komşu sacın altına girer | `kaynak … bindir` |
| Üçgen dağılımı | eşik boyunca iğne gibi üçgenler alçak güneşte çizik gösterirdi | kenarlar yeniden taranır, yüzey pürüzsüz kalır | `butce esit` |
| Gerçek ışık | alçak güneşte yuvarlak yüzeyde basamaklı gölge | gölgenin başladığı yer yumuşak | her arabada |

İki eski kusur da düzeldi: iki parçalı stop çarpmada sahte bir köşe bırakıyordu, Bracco'nun motor bölmesinde ön kapağın ortası çukur kalıyordu.

## Ne arabadan gelir, ne stüdyodan, neyi oyun yapmalı

| | |
|---|---|
| **Arabadan gelir** (oyuna olduğu gibi gider) | bütün yüzeyler, farlar, jant, kabin, motor, bagaj, çamurun kabuğu; malzemeler ve desenler; açıklık ve yaşanmışlık verisi; ezilme ve sürüş verisi |
| **Yalnız stüdyoda** | "Yol" sahnesi ve ışığı, **Gerçek ışık** kipi, fotoğrafların netliği |
| **Oyunun çizicisi yapmalı** | yeni çekirdeği almak; mercek satırları ([isik.md](../../isik.md)); yaşanmışlık satırları ve çamuru ne zaman sereceği ([yasanmislik.md](../../yasanmislik.md)) |

## Ne kadar gerçek, ne eksik

- **İyi:** oran ve duruş, yüz, stoplar, kabin ve torpido, motor bölmesi, bagaj ağzı, çamur.
- **Zayıf:** lastik, fren diski ve kalıp plastik hâlâ hesapla üretilen doku. Koltuk derisinde oturma kırışığı yok. Camlarda yalnız toz var, çamur ve yağmur izi yok.
- **Ağır:** bütün garajla aynı sınıfta, en yakın hâli 1,6 milyon üçgen; çamur 140-220 bin ekler.
- **Denenmedi:** gerçek ekran kartında ve oyunun içinde. Ad yalnız internette arandı, marka tescil araştırması yapılmadı.

## Sayılar

| | |
|---|---|
| Üçgen, LOD0 / 1 / 2 / 3 | 1,56 milyon / 649 bin / 232 bin / 126 bin |
| Motor ve sürüş | 3,0 L çift turbo V6, 345 kW, dört çeker, 8 ileri; 0-100 4,0 sn, 288 km/s, 100'den duruş 33 m, viraj 1,01 g (`surustest`). Sınıf tahmini, ölçülmüş bir araba değil |
| Sac kusuru | sacdan taşan parça yok (`skintest`), sacın ters yüzü araba görüntüsünün binde 1,8'inde (`leaktest`; sınır 3) |
| Lambalar | hiçbir lambanın içi camının ya da sacın dışına çıkmıyor (`fartest`) |
| Sürücünün gözü | 0 kusur, yolun hiçbir yeri kapanmıyor (`seattest`), camsız görünen kabin yok (`camtest`) |
| Çarpma, hasar, hareket | temiz (`crushtest`, `damagetest`, `harekettest`) |
| Çamur | bütün arabalarda ve rastgele arabalarda temiz (`mudtest`) |
| Eski arabalar | 20'sinin 19'u birebir aynı; Bracco'da motor bölmesinin ön kapağındaki çukur kapandı |
| Windows | 21 arabanın parça ve üçgen sayısı Linux ile aynı |
