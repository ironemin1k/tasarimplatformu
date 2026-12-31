# Bracco: doksanların hızlı station wagon'u

Adı bir av köpeğinden gelir: uzun koşar, eve de aynı köpek döner. Araba da öyle düşünüldü; hafta içi yük taşıyan, dağ yolunda altı silindirle nefes alan bir aile arabası. Garajda hiç gerçek wagon ve hiç doksanlar arabası yoktu.
4,55 m uzunluk, 2,70 m dingil arası, 1,38 m yükseklik, 1540 kg. Tarifi 127 bayt (`presets/bracco.vveh`); çizimi `tools/yuzeyler/bracco.txt`.

Buradaki görüntüler arabanın oyuna giden üçgenlerinden, stüdyonun **Gerçek ışık** kipiyle alındı; rötuş yok. "Yol" sahnesi yalnız stüdyoda var. Dış görünüşlerde yaşanmışlık 0,28.

![Önden üç çeyrek](on.jpg)
![Arkadan üç çeyrek](arka.jpg)
![Yandan](yan.jpg)

| | |
|---|---|
| ![Önden](onden.jpg) | ![Arkadan](arkadan.jpg) |
| ![Far](far.jpg) | ![Stop](stop.jpg) |
| ![Jant](jant.jpg) | ![Kapı kolu](kol.jpg) |
| ![Sürücünün gözünden](kabin.jpg) | ![Orta konsol](orta.jpg) |
| ![Yolcu tarafı](kabin2.jpg) | ![Koltuklar](kabin3.jpg) |
| ![Motor](motor.jpg) | ![Motor, turbo tarafı](motor2.jpg) |
| ![Bagaj](bagaj.jpg) | ![Kapılar açık](kapilar.jpg) |

![Her yeri açık](acik.jpg)

Yarım önden 52 km/s'te çarpınca:

![Çarpmadan sonra](carpma.jpg)

## Tasarımın fikri

- **Oran.** Dingil arası teker çapının 4,15 katı, yükseklik uzunluğun 0,30'u. Kaput uzun, burun alçak; kuyruk kısa tutuldu, arka cam hafif yatık. Kutu gibi değil, koşan bir wagon.
- **Tek çizgi.** Farın üstünden başlayan kırım kapı kollarının hizasından geçip stop lambasının üstünde biter; gövdedeki bütün yansıma onu izler.
- **Yüz.** Üç parça far: solda dikey oluklu kalıp camlı uzun, ortada mercekli kısa, köşede amber sinyal. Aralarında ince çubuklu bir ızgara.
- **Arka.** Boydan boya piramit dokulu stop; ortasında arabanın adı, altında reflektör, iki yanında geri vites. Seksenlerin sonunda ışık böyle yapılırdı: led değil, kalıp cam ve ampul.
- **Renk.** Ametist metalik, şampanya örgü jant, içeride tütün deri ve kazayağı kumaş.

## Dört fikir

Aynı ölçülerle dört ayrı gövde çizildi, aynı açılardan karşılaştırıldı.

![Dört gövde fikri](fikirler.jpg)

Kısa kuyruklu, arka camı hafif yatık olan seçildi: hem yük taşıyacak gibi duruyor hem de hızlı.

## Bu araba için modüle eklenenler

Hepsi modülde durur, sonraki arabalar da kullanır.

| Yer | Eskiden | Şimdi | Sayfadaki sözü |
|---|---|---|---|
| Kir ve aşınma | yoktu, her araba tertemizdi | toz, yol çamuru, fren tozu, taş izi, vernik çiziği, sileceğin temizlediği cam; bütün arabalarda | [yasanmislik.md](../../yasanmislik.md) |
| Far ve stop | ışık çubukları ve düz merceklerden | kalıp cam: arkasında gerçek piramit, dikey oluk ya da yastık; köşeli parabol ayna, ampul | `optik`, `aynali`, `huzme` |
| Far çanağı | düz ağızlı kutu; burnun döndüğü yerde camın önüne taşardı | ağzı camın kıvrımını izler, hep camın 6 mm ardında kalır | `aynali … izle` |
| Bagaj | koltuk arkası düz kutu | wagon bagajı: ray, lastik, bağlama halkası, yan ağ, sarmal örtü, boyalı ağız çerçevesi ve fitil | `yukzemin`, `rulo`, `file`, `halka`, `pervaz` |
| Kapak | havada dururdu | iki parçalı gazlı amortisör, kapakla birlikte uzar | `amortisor` |
| Arka cam | düz | ısıtma telleri ve arka silecek; silecek yayı tozda iz bırakır | `isitma`, `arkasilecek` |
| Kapı kolu | gömme şerit | siyah çerçeve içinde çekmeli kapak, parmak yuvası, kilit | `kapikolu tip=kanat` |
| Kapı eşiği | boş | arabanın adını taşıyan metal levha | `esik` |
| Kabin | dokunmatik ekran | kasetçalar, üç düğmeli klima, el freni; kazayağı kumaş (hesapla dokunur) | `teyp`, `klima`, `elfreni`, `Seat_Kazayagi` |
| Koltuk başlığı | direkler koltuğun önünden inerdi, kumaşın kenarı açıktı | direkler sırtlığın tepesindeki bilezikten girer, kumaş biyeyle biter | `baslik … yuva= biye=` |
| Düğmeler | anlamsız işaretler | sis farı, arka sis, rezistans, dörtlü, arka silecek, kilit, koltuk ısıtma, cam | `tuslar … isaretler=` |
| Motor | dik dört ve yeni motorlar | yatık sıralı altı, turbo ve altın ısı kalkanı, emme haznesi, kule çubuğu | `motor tarz=sirali` |
| Motor bölmesi | siyah kaplama | boyalı, derin iç çamurluk; cam altına kadar kapalı | `bolme cukur ortu`, `kaput_ic temiz` |

## Ne arabadan gelir, ne stüdyodan, neyi oyun yapmalı

| | |
|---|---|
| **Arabadan gelir** (oyuna olduğu gibi gider) | bütün yüzeyler, farlar, jant, kabin, motor, bagaj; malzemeler ve desenler; açıklık ve yaşanmışlık verisi; ezilme ve sürüş verisi |
| **Yalnız stüdyoda** | "Yol" sahnesi ve ışığı, **Gerçek ışık** kipi, fotoğrafların netliği |
| **Oyunun çizicisi yapmalı** | yeni çekirdeği almak; mercek satırları ([isik.md](../../isik.md)), yoksa farlar ve stoplar düz cam görünür; yaşanmışlık satırları ([yasanmislik.md](../../yasanmislik.md)), yoksa araba tertemiz kalır |

## Ne kadar gerçek, ne eksik

- **İyi:** oran ve duruş, stop ve farların camı, jant, kabin, motor bölmesi, açık bagaj ve kapılar, tozun gövdede oturuşu.
- **Zayıf:** kapının alt yarısı sade. Tavan döşemesi düz. Çamur kabarmaz, yalnız rengi vardır.
- **Hesapla üretilen:** lastik, fren diski, kalıp plastik ve kazayağı dokusu taranmış değil (deri, halı ve döşeme taranmış).
- **Ağır:** bütün garajla aynı sınıfta, en yakın hâli 1,5 milyon üçgen.
- **Denenmedi:** gerçek ekran kartında ve oyunun içinde. Ad yalnız internette arandı, marka tescil araştırması yapılmadı.

## Sayılar

| | |
|---|---|
| Üçgen, LOD0 / 1 / 2 / 3 | 1,53 milyon / 639 bin / 259 bin / 126 bin |
| Motor ve sürüş | 2,8 L sıralı 6 turbo, 210 kW, arkadan itiş, 5 ileri; 0-100 5,8 sn, 248 km/s, 100'den duruş 34 m, viraj 1,03 g (`surustest`). Sınıf tahmini, ölçülmüş bir araba değil |
| Sac kusuru | sacdan taşan parça yok (`skintest`), sacın ters yüzü araba görüntüsünün binde 2,8'inde (`leaktest`; sınır 3) |
| Lambalar | hiçbir lambanın içi camının ya da sacın dışına çıkmıyor (`fartest`, yeni sınama; 20 arabada koşar) |
| Sürücünün gözü | 0 kusur (`seattest`), camsız görünen kabin yüz binde 3 (`camtest`) |
| Çarpma, hasar, hareket | temiz (`crushtest`, `damagetest`, `harekettest`) |
| Eski arabalar | 18'inin bütün parçaları birebir aynı. Martora'da yeni sınama bir kusur buldu: stop lambasının dış ucunun camı yoktu ve bagaj açılınca lamba gövdede delik bırakıyordu; düzeltildi |
