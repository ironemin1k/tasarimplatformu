# Pettirosso: oyunun ilk arabası

Adı kızılgerdan demek: insana en yakın duran, her kış aynı bahçeye dönen küçük kuş. Araba da öyle düşünüldü. Oyuncunun ilk arabası, küçük, güler yüzlü ve onu tanıdıkça ayrıntısı çıkan bir araba.
3,61 m uzunluk (tamponlarla), 2,24 m dingil arası, 1,56 m genişlik (aynalarla 1,71), 1,40 m yükseklik, 780 kg. Tarifi 131 bayt (`presets/pettirosso.vveh`); çizimi `tools/yuzeyler/pettirosso.txt`.

Buradaki görüntüler arabanın oyuna giden üçgenlerinden, stüdyonun **Gerçek ışık** kipiyle alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var.

![Önden üç çeyrek](on.jpg)
![Arkadan üç çeyrek](arka.jpg)
![Yandan](yan.jpg)

| | |
|---|---|
| ![Far](far.jpg) | ![Stop](stop.jpg) |
| ![Jant](jant.jpg) | ![Motor](motor.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Yolcu tarafı](kabin2.jpg) |
| ![Arka koltuk](kabin3.jpg) | ![Kontakta deri anahtarlık](anahtar.jpg) |
| ![Bagaj ve bavul](bagaj.jpg) | ![Kapılar açık](kapilar.jpg) |
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |

Yarım önden 45 km/s'te çarpınca (stüdyonun hızlı görüntüsü):

![Çarpmadan sonra](carpma.jpg)

## Tasarımın fikri

- **Göğüs.** Mercan kızılı yüzden başlar, gözleri içine alır, kapıda göğüs gibi sarkar ve kuyruğa doğru yeniden kalkar. Sırt fildişi. İki rengin arasındaki krom çizgi boya sınırı değil, sacın gerçek kırımı üstünde durur.
- **Yüz.** Büyük, birbirinden uzak yuvarlak farlar, dar ve yukarıda bir ağız, uçları kalkan krom tampon. Farların üstünde ince birer krom kaş var; açık göz şaşkın, hafif kapalı göz sevecen durur. Kaputun kolu kuşun gagası.
- **Oran.** Dingil arası teker çapının 3,76 katı, yükseklik uzunluğun 0,39'u; teker bugünkü küçük arabalar gibi köşede durur, gövde altmışlardaki gibi yuvarlaktır.
- **Tanıdıkça çıkanlar.** Kontakta deri anahtarlık, direksiyonun göbeğinde ve arka direkte mine kuş, gösterge altında açık raf, kapıda cam kolu, bagajda kayışlı bavul, kaputun altında deri takım rulosu.

## Beş fikir

Aynı ölçülerle beş ayrı gövde çizildi, aynı açılardan karşılaştırıldı.

![Beş gövde fikri](fikirler.jpg)

Üç hacimli olan seçildi: kabini ayrı bir baş gibi duruyor, bagajı var ve bilinen küçük arabaların hiçbirine tek başına benzemiyor.

## Ghiro ile yan yana

Solda bir önceki küçük arabamız Ghiro, sağda Pettirosso; açılar ve sahne aynı.

![Ghiro ve Pettirosso](ghiro-yaninda.jpg)

## Bu araba için modüle eklenenler

Hepsi modülde durur, sonraki arabalar da kullanır.

| Yer | Eskiden | Şimdi | Sayfadaki sözü |
|---|---|---|---|
| Yuvarlak far | düz bir çanak ve mercek | ellili yılların farı: çanak ayna, başlıklı ampul, park ampulü, arkadan üç bölge oluklu kalın cam, vidalı çember | `yuvarlak … klasik` |
| Far çevresi | far sacın üstüne konurdu | sac çembere doğru tek süpürmeyle kalkar, yakındaki çizgi ve derzden önce durur; farın üstünde kaş | `akis`, `kirpik` |
| Motor | plastik kapaklı yeni motorlar | dik dört silindir, yuvarlak hava süzgeci, karbüratör, dağıtıcı ve bezli kablolar, dinamo, kayış, pervane, pirinç hazneli radyatör, çift korna, akü, etiket, takım rulosu | `motor tarz=eski` |
| Motor bölmesi | siyah plastik kaplama | boyalı sac, preslenmiş boğumlar | `bolme … sade` |
| Bagaj | düz kutu | eşiğe uyan eğik ağız; kayışlı bavul | `sandik ust=ön/arka`, `bavul` |
| Kabin | sayfada yoktu | kontak ve deri anahtarlık, cam kolu, krom korna yayı, kendi renginde ayak duvarı | `anahtar`, `krank`, `direksiyon korna`, `zemin duvar` |
| Bagaj ağzı | kapağın çizgisi kaynak şeridinden geçerken kırılır, sacla kutunun arası siyah kalırdı | kaynaktan tek düzgün eğriyle, kıvrık kenarla geçer; ağızdan kutuya boyalı iç sac iner | `kaynak … duzgun`, `sandik oluk` |
| Saat | hız göstergesi gibi yarım yay | 12 tepede, akrep ve yelkovanlı; ibreleri `MotionState::clock` döndürür | `kadran saat` |
| Kadran | rakamlar yüzün bir milim önünde durur, güneşte gölgeleri çift yazı gibi görünürdü | yüze basılı rakamlar | `kadran baski` |
| Gövde | sayfada yoktu | mine arma, ayaklı ince plaka, kaynak dikişine kendi boyası, jant sacının arkası | `arma`, `plaka ayakli`, `kaynak mal`, `disk sirt` |

Eski bir kusur da düzeldi: ön camı ortadan çizilen arabalarda camın ortasında içeriden siyah bir çubuk görünebiliyordu.

## Ne arabadan gelir, ne stüdyodan, neyi oyun yapmalı

| | |
|---|---|
| **Arabadan gelir** (oyuna olduğu gibi gider) | bütün yüzeyler, farlar, jant, kabin, motor, bagaj, alt taban; malzeme değerleri ve desenleri; açıklık verisi; ezilme ve sürüş verisi |
| **Yalnız stüdyoda** | "Yol" sahnesi ve ışığı, **Gerçek ışık** kipi, fotoğrafların netliği |
| **Oyunun çizicisi yapmalı** | yeni çekirdeği almak; Cetonia ile gelen açıklık ve mercek satırları ([isik.md](../../isik.md)); `Lamp_Mirror` malzemesi. Mercek satırları yoksa farın camı düz görünür |

## Ne kadar gerçek, ne eksik

Karşılaştırma gözle yapıldı: gerçek küçük arabaların yayımlanmış fotoğrafları, Ghiro ve Cetonia ile.

- **İyi:** oran ve duruş, far, jant ve kapak, kabinin biçimi ve ışığı, kaputun altı, gövdedeki yansıma akışı.
- **Zayıf:** arka yüz arabanın en sade yeri. Kapı içleri sade.
- **Hesapla üretilen:** lastik, krom, bakalit ve boya dokusu taranmış değil (deri, kumaş ve halı taranmış). Toz, pas, çizik gibi yaşanmışlık yok; bağ kurulan bir araba için en çok işe yarayacak eksik bu.
- **Denenmedi:** gerçek ekran kartında ve oyunun içinde. Ad yalnız internette arandı, marka tescil araştırması yapılmadı.

## Sayılar

| | |
|---|---|
| Üçgen, LOD0 / 1 / 2 / 3 | 1,51 milyon / 627 bin / 254 bin / 126 bin |
| Motor ve sürüş | 1,1 L sıralı 4, 52 kW, arkadan itiş, 4 ileri; 0-100 14,2 sn, 143 km/s, 100'den duruş 54 m, viraj 0,78 g (`surustest`). Sınıf tahmini, ölçülmüş bir araba değil |
| Sac kusuru | sacdan taşan parça yok (`skintest`), sacın ters yüzü araba görüntüsünün binde 1,1'inde (`leaktest`; sınır 3) |
| Sürücünün gözü | 0 kusur (`seattest`), camsız görünen kabin yüz binde 1 (`camtest`) |
| Çarpma, hasar, hareket | temiz (`crushtest`, `damagetest`, `harekettest`) |
| Bütün sınamalar | 160 / 160 geçti. Eski arabaların duran hâli birebir aynı kaldı; yalnız Damigella'nın ön cam fitili ortadaki çubuk düzelince değişti. Çelik tamponlu Garzetta'da çarpınca artık tamponun arkasından köpük çıkmaz |

