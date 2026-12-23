# 40 rastgele araç denetimi (23.12.2026)

Tohum 1001–1040 ile 40 rastgele araç üretildi. Her biri ölçüm aracından (`tools/audit40.cpp`) geçti, önden ve arkadan görüntülenip tek tek incelendi. Amaç: rastgele üretimde bile estetik açıdan kusurlu ya da başka bir markaya fazla benzeyen araç çıkmaması.

![40 araç, önden (düzeltmelerden sonra)](kat40.jpg)
![40 araç, arkadan (düzeltmelerden sonra)](kat40_arka.jpg)

## Ölçüm

- 40 aracın hepsinde kısa/uzun far, fren, stop, sinyal ve geri vites ışığı var.
- NaN ya da bozuk koordinat yok. İç parçalardan dışarı taşan yok.
- `audit40` dış parçalar arasındaki bütün temasları sayar; çoğu tasarım gereği olan oturmalardır (tampon kaplaması ile trimi, çamurluk ile gövde). Yeni ızgaralar listeye hiç girmedi.

## Marka ve hukuk riski: neler değişti

Tasarımlar biçim olarak korunan, tanınmış "marka yüzü" işaretlerine fazla yaklaşıyordu. Bunlar, aracın neye benzediğine bakmadan rastgele seçildiği için her an çıkabiliyordu.

| Önce | Neden riskli | Sonra |
|---|---|---|
| Yedi Yarık: yuvarlak farlar arasında yedi dikey yarık | Bir arazi aracı markasının tescilli ızgara işaretine çok yakın | **Kademeli Yarıklar**: aşağı doğru daralan dört yatay yarık |
| Kalkan: burnun ortasında dar, uzun, krom çerçeveli kalkan | Bir İtalyan markasının tanınan ızgara işareti | **Geniş Arma**: geniş, alçak, köşeleri pahlı arma |
| Çift Bölmeli: ortada yan yana iki dik bölme | Bir Alman markasının ikiz ızgara işareti | **Üst-Alt Bölmeli**: üst üste iki geniş bölme |
| Oval, Dikey Çıtalı | Bir İtalyan GT markasının oval ve dikey çıta işareti | **Oval, Yatay Çıtalı**, biraz daha yassı |
| Geniş GT Ağzı: alta doğru genişleyen ağız, krom yatay çıtalar | Bir İngiliz GT markasının ızgara silueti | Üstte geniş ağız, içi petek örgü |
| Dikey Şelale: dik, uzun, krom çerçeveli dikey çıtalı tapınak ızgarası | Bir lüks markanın tapınak ızgarası | Aynı desen, yatay oranda (geniş ve alçak) |
| Stop "Üç dikey blok": her yanda üç dik kırmızı çubuk | Bir muscle otomobilin tanınan üçlü stop işareti | **Kademeli üç blok**: dışa doğru kısalan üç oda, ışıklar yatay |
| Arma: halka içinde tek V | Halka içinde harf, bilinen bir rozete çok yakın | V ve üstünde kule tepesi çizgisi (Val + torre) |
| Gövde adı "Strale" | 1966'da bir İtalyan üreticinin kullandığı model adı | **Ruvera** (eski dosyalar açılır; kimlik "strale" olarak kaldı) |

![Izgaralar önce ve sonra](izgara_once_sonra.jpg)
![Kademeli üç blok stop ve yeni arma](stop_kademeli.jpg)

Belgelerde ve kaynak yorumlarında hazır sınıfların yanında yazan gerçek model adları kaldırıldı. Yayımlanmış iz genişliği tablosu yalnız ölçü kaynağı olarak duruyor. Hazır sınıfların resimleri yeni ızgaralarla yeniden çekildi.

Bu bir hukuk görüşü değildir. "Valtorre", "Ruvera" ve diğer gövde adları web aramasında otomobil markası ya da model adı olarak çıkmadı, ama resmi marka tescil taraması yapılmadı. Ürün çıkmadan önce bir marka avukatına baktırılması önerilir.

## Estetik

- Bronz far içi açık bakır tonundaydı ve stüdyo ışığında karton gibi görünüyordu. Koyu eloksal bronza çekildi.
- Diğer 39 araçta göze batan geometri hatası görülmedi.

## Bilinen

- Bazı gövdelerde bagaj kapağının yan derzi stop lambasının ortasından geçiyor (lamba iki parçaya bölünüyor). Gerçek araçlarda da olur, ama derzin odalar arasına denk gelmesi daha temiz durur. Ayrı iş.
- Stop testi LOD1: 2651 stoptan 69'unda kesişme (önce 70). Bagaj derzinin stopu bölmesi sonraki turda giderildi: [kabin-derz](../kabin-derz/).

## Testler

`ctest` 8/8, `reptest` 0 fark, `gensweep` 108 araç 0 hata, `tailtest` LOD1 69/2651.
