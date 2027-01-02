# Falena: otuzların akıcı kupesi

Falena gece kelebeği demek. Otuzlarda araba ilk kez makineye değil, havada süzülen bir şeye benzetildi; bu araba da oradan doğdu. Kanat gibi açılan dört çamurluk, kaputun ortasından kuyruğa inen tek bir sırt, duyarga gibi taranmış bir ızgara. Garajda savaş öncesinden hiçbir araba yoktu.
4,72 m uzunluk, 2,90 m dingil arası, 1,34 m yükseklik, 1480 kg. Tarifi 127 bayt (`presets/falena.vveh`); çizimi `tools/yuzeyler/falena.txt`.

Buradaki görüntüler arabanın oyuna giden üçgenlerinden, stüdyonun **Gerçek ışık** kipiyle aynı hesapla alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var. Dış görünüşlerde yaşanmışlık 0,15.

![Önden üç çeyrek](on.jpg)
![Arkadan üç çeyrek](arka.jpg)
![Yandan](yan.jpg)

| | |
|---|---|
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |
| ![Far ve ızgara](far.jpg) | ![Stop](stop.jpg) |
| ![Jant ve kampana](jant.jpg) | ![Kapı kolu ve ayna](kol.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Göstergeler](saat.jpg) |
| ![Yolcu tarafı](kabin2.jpg) | ![Koltuklar](kabin3.jpg) |
| ![Motor](motor.jpg) | ![Motor, öteki yanı](motor2.jpg) |
| ![Bagaj](bagaj.jpg) | ![Kapılar açık](kapilar.jpg) |
| ![Bagaj kapağındaki gece kelebeği](arma.jpg) | ![Alttan](alt.jpg) |

![Her yeri açık](acik.jpg)

Çamurda, stüdyonun **Çamur** kaydırıcısı 0,6'da:

![Kalın çamurla](camur.jpg)

Yarım önden 52 km/s'te çarpınca:

![Çarpmadan sonra](carpma.jpg)

## Tasarımın fikri

- **Oran.** Dingil arası teker çapının 4,14 katı, yükseklik uzunluğun 0,28'i. Kaput arabanın yarısına yakın; sürücü arka aksın hemen önünde oturur. Tavan en yüksek yerinden kuyruğa tek bir eğriyle iner.
- **Tek çizgi.** Ön çamurluğun tepesi kapının üstünde alçalır, arka tekerde yeniden yükselir. Koyu ile açık boya bu çizgide buluşur, aralarında ince bir krom şerit var.
- **Yüz.** Dik duran badem bir ızgara; telleri ortadaki saptan duyarga tüyü gibi ayrılır. Yanında damla farlar ve yaprak biçimli iki hava ağzı.
- **Arka.** Omurga aşağıda açılıp iki çamurluğun arasına yatar ve tek bir eğriyle plakaya iner. İki yanında iki küçük cam, çamurluğun sırtından çıkan damla stoplar, arka tekeri yarı örten etek.
- **Renk.** Gece mavisi çamurluk, şampanya gövde; içeride konyak deri, ceviz, fildişi direksiyon ve lacivert halı.
- **Başlangıç.** Aynı ölçülerle dört kaba gövde kuruldu; en alçak tavanlı, kabini en geride duran seçildi.
- **Arma.** Bagaj kapağında kanatları geriye yatmış krom bir gece kelebeği. Kimsenin markası değil, yalnız bu arabanın.

## Bu araba için modüle eklenenler

Hepsi modülde durur, sonraki arabalar da kullanır.

| Yer | Eskiden | Şimdi | Sayfadaki sözü |
|---|---|---|---|
| Lastik, disk, karbon, kalıp plastik | tekdüze dokular | baştan yapıldı; lastik ve diske gerçek kauçuk ve çelik taraması bindi, plastik taramadan gelir. **Bütün arabalarda** | [isik.md](../../isik.md) |
| Lastik biçimi | yalnız bugünün alçak lastiği | otuzların yüksek, yuvarlak sırtlı lastiği: zikzak dört oluk, omuzdan inen çubuklar | `lastik tip=capraz` |
| Motor | savaş öncesinden motor yoktu | iki kapaklı sıralı sekiz: çan biçimli üç karbüratör, bakır borular, pirinç rakorlar, emaye manifold | `motor tarz=sekiz` |
| Motor bölmesi | burnu küt kaputa göre | sivri burunlu kaputun altını izler | `bolme … sivri contason=` |
| Kaput havası | yoktu | sacdan basılmış panjurlar | `panjur` |
| Izgara | çubuk, petek, kare | tüy: bir saptan ayrılıp ucuna doğru kıvrılan teller | `izgara … desen=tuy` |
| Far | gövdeye gömülü | damla biçimli ayrı far gövdesi | `yuvarlak … damla=` |
| Direksiyon | dolu kollar | dörder yaylı telden kollar | `direksiyon … banjo=` |
| Altı | düz kaplama | dönemin merdiven şasisi, traversler, susturucu; boru susturucudan sonra ikiye ayrılıp iki uca varır | `sasi … ikiz=` |
| Kampana | düz silindir | kanatçıklı alüminyum, içinde demir gömlek, tekerin içinde | `fren … kampana` |
| Taban | burnun altında dümdüz ileri uzanırdı | burna ve kuyruğa doğru yükselir, alttan görünmez | `taban … burun= kuyruk=` |
| Çamurluk içi | kenarda sacdan taşabiliyordu | sacın gerçek yüksekliğini izler | `davlumbaz … kirp` |
| Kapı | kabuğun kenarı kartın önünden görünebiliyordu | kapı kartının arkasında biter | `kapi_kabuk … kart=` |
| Koltuk | yanında hep elektrikli ayar düğmeleri | elektrikten önceki koltuk | `koltuk … dugmesiz` |
| Metal | düz | perlaj: dizi dizi taşlanmış yuvarlaklar; bu motorun ön panosunda | `Dash_Perlaj` |
| Çarpma | çarpınca kablosundan sarkan bir stopun arkasında, yanındaki lambaların arkalıkları da havada asılı kalıyordu | yalnız sarkan lambanın arkalığı çizilir. **Birden çok lambası olan bütün arabalarda** | `vk_break` |
| Sürüş | sıralı sekiz yoktu | `EngineType::I8` | `vk_drive` |

![Eski ve yeni lastik, disk, karbon](doku.jpg)

Solda eski, sağda yeni dokular; üstte Bracco, altta Cetonia, aynı ışık. Fark uzaktan küçük kalır, en çok lastiğin yanağında ve yakından belli olur.

## Ne arabadan gelir, ne stüdyodan, neyi oyun yapmalı

| | |
|---|---|
| **Arabadan gelir** (oyuna olduğu gibi gider) | bütün yüzeyler, farlar, jant, kabin, motor, bagaj, şasi; malzemeler ve desenler; açıklık ve yaşanmışlık verisi; ezilme ve sürüş verisi |
| **Yalnız stüdyoda** | "Yol" sahnesi ve ışığı, **Gerçek ışık** kipi |
| **Oyunun çizicisi yapmalı** | yeni çekirdeği ve yeni `valtorre.vkit` dosyasını birlikte almak; `detailKind` 29 ve 30'u tanımak ([isik.md](../../isik.md)). Mercek ve yaşanmışlık satırları Bracco'dakiyle aynı |

## Ne kadar gerçek, ne eksik

- **İyi:** oran ve duruş, çamurlukların akışı, ızgara ve damla farlar, telli jantlar, kabin, motor, bagaj ve açık kapılar.
- **Zayıf:** kapının yan kenarı sade: kilit dili ve menteşe çizilmedi; bagaj kapağının menteşesi de görünmez. Arka aks tabanın üstünde kalır, alttan bakınca yalnız egzoz ve şasi görünür. Direksiyon göbeği sade; küçük göstergelerin rakamları sürücü koltuğundan zor okunur.
- **Hesapla üretilen:** karbon bütünüyle; lastik ve diskin deseni (ince dokusu taranmış).
- **Ağır:** en yakın hâli 1,53 milyon üçgen, bütün garajla aynı sınıfta.
- **Denenmedi:** gerçek ekran kartında ve oyunun içinde. Ad yalnız internette arandı: aynı adda araba çıkmadı, en yakını az bilinen bir İskoç süper sporu olan "Falen". Marka tescil araştırması yapılmadı.

## Sayılar

| | |
|---|---|
| Üçgen, LOD0 / 1 / 2 / 3 | 1,53 milyon / 621 bin / 256 bin / 126 bin |
| Motor ve sürüş | 3,3 L sıralı 8, 118 kW, arkadan itiş, 4 ileri, arkada sabit aks; 0-100 10,6 sn, 183 km/s, 100'den duruş 51 m, viraj 0,76 g (`surustest`). Sınıf tahmini, ölçülmüş bir araba değil |
| Sac kusuru | sacdan taşan parça yok (`skintest`), sacın ters yüzü araba görüntüsünün binde 0,9'unda (`leaktest`; sınır 3) |
| Lambalar | hiçbir lambanın içi camının ya da sacın dışına çıkmıyor (`fartest`) |
| Sürücünün gözü | 0 kusur (`seattest`), camsız görünen kabin yok (`camtest`) |
| Çarpma, hasar, hareket | temiz (`crushtest`, `damagetest`, `harekettest`) |
| Bütün takım | 204 sınamanın hepsi Sparviero ile aynı garajda geçti |
| Eski arabalar | 21'inin biçimi aynı; yalnız Pettirosso'nun bagaj kapağında orta çizgideki dört üçgen kaynak kuralıyla değişti. Görünüşte lastik, disk, karbon ve plastik dokuları yenilendi. Çarpmada gövdeye gömülü yan camlar da artık kırılır |
| Windows | `AracStudyosu.exe` wine ile açıldı; 22 arabanın parça ve üçgen sayısı Linux'takiyle aynı |
