# Çizilmiş araçlar: rastgele üretim, sürücü görüşü, farlar

**Rastgele araç üret** artık birbirinden habersiz parçaları karıştırmıyor. 26 sınıfın her biri bir bütün olarak çizildi (gövde çizgileri, far, ızgara, tamponlar, stop, jant, torpido); rastgelelik yalnızca o tasarımın birbirine uyan seçenekleri, renkleri ve küçük ölçü oynamaları arasında seçiyor. Çizimler okunabilir metin: [tools/cizimler](../../../tools/cizimler), derlemeye `tools/cizim_gom.py` ile giriyor. `.vveh` tarifi yalnızca tasarımın numarasını taşıdığı için yaklaşık 135 bayt.

Aşağıdaki sayfalardaki araçlar **seçilmedi**: tohum 1001'den 1024'e art arda.

![24 rastgele araç, önden](rastgele-24-on.jpg)

![Aynı 24 araç, arkadan](rastgele-24-arka.jpg)

## Sürücü koltuğundan

![Aynı 24 araç, sürücünün gözünden](surucu-24.jpg)

![Aynı 24 araç, sağa ve arkaya bakınca](surucu-arkaya-24.jpg)

## Farlar

Gündüz (kapalı ve gündüz farı), gece ön, gece arka; tohum 1001–1008.

![Farlar ve stoplar](farlar.jpg)

## Önce ve sonra

Aynı tohum, bir önceki sürüm (28b2e40) ve bu sürüm. Önceki sürümün en kötü durumlarından seçildi.

![Önce ve sonra](once-sonra.jpg)

## Ne düzeldi

| Eskiden | Neden | Şimdi |
|---|---|---|
| Yüzler karikatür gibi: küçük gözler, burun ortasında küçük ızgara, tamponla ilgisiz ağız | far, ızgara, tampon ve gövde ayrı tablolardan rastgele geliyordu | her sınıfın yüzü bir arada çizildi |
| Sürücünün gözü tavan döşemesinin içinde ya da üstünde | göz yüksekliği gövdeden bağımsızdı | göz, koltuk ve torpido o aracın tavanına ve camına göre yerleşiyor |
| İç mekân gece gibi karanlık, güneşlikler yolu kapatıyor, ayna yola bakmıyor | kabin ışığı ve parça açıları | kabine ışık giriyor, güneşlikler tavana yatık, ayna sürücüye dönük |
| Arkaya bakınca boyalı sac, tekerlek yuvasının içi ve testere dişi malzeme kenarları | döşeme sınırları üçgen kenarlarını izliyordu | sınırlar düz çizgiyle kesiliyor, tekerlek yuvası ve bagaj kapağının içi kaplı |
| Farın içi düz bir tabak | mercek ve reflektörün arkasında derinlik yoktu | kalıplı iç kasa, derinlik, kalın kenarlı mercek, ayrı gündüz farı ve sinyal |
| Açık renk araçlarda ön tampon köşesinde siyah blok; stopun kırmızı camı altında beyaz görünen tabla | malzeme seçimi | gövde rengi köşe; camın altında kırmızı krom |

## Ölçümler

| Kontrol | Sonuç |
|---|---|
| `pagetest`: 26 tasarımın bütün far, ızgara, tampon ve stop seçenekleri ve karışımları | 199 araç, 0 hata, eksik ışık yok |
| `seattest`: sürücü yerinden bütün yönlere, 180 rastgele araç (tohum 1–60, 501–620) | 0 kusur; yolun en çok %22'si kapanıyor (iki direk arası dar olan klasikte), görünen çıplak sac en çok %0,28 |
| `roadtest`: parça çakışması ve kopuk ışık, 60 araç LOD2 + 40 araç LOD3 | 0 |
| `drivetest`: süspansiyon ve direksiyon sonunda tekerlek boşluğu, 26 tasarım | 0 temas |
| `classtest`: ölçü ve ezik sac, 26 sınıf | 0 hata |
| `gensweep`, `damagetest`: 9 gövde | 0 hata |
| Windows, Visual Studio 2022 ve 2026 derleyicileri: `pagetest` 277 araç, `seattest` 24, `roadtest` 30, `classtest` 26; stüdyonun açılışı, sürücü görüşü ve öz testi (yazılımsal OpenGL) | 0 hata |
| Tarifin aynı aracı vermesi (`reptest`), tarif okuma-yazma (6656 tarif) | bit bit aynı, 0 hata |
| Kurma süresi (bulut makinesi, tek iş) | ortanca yaklaşık 0,5 sn |
| Üçgen | LOD0 780–880 bin, LOD1 360–390 bin, LOD2 155–190 bin, LOD3 97–118 bin |

## Windows'ta bulunan hata

Yeni Visual Studio derleyicisi (2026), burun ve kuyruk yüzeyinin tablosunu okuyan bir satırı yanlış çeviriyordu: tampon ağızları kesilemiyor, bazı tasarımlarda stüdyo çöküyordu. Linux'ta görünmeyen bu hata, derlenen exe Windows'ta çalıştırılınca çıktı. Satır yeniden yazıldı; `pagetest`, `seattest` ve yeni exe'nin öz testi artık her gönderimde Windows'ta da koşuyor.

## Hâlâ eksik olan

- **Forza Horizon 6 düzeyinde değil.** Oranlar, yüzler ve kabinler inandırıcı; ama o oyundaki araçlar tek tek elle modelleniyor. Burada gövde yüzeyleri ortak bir dil taşıyor (yan yüzeyler birbirine yakın), elektrikli tasarımların önü sade, klasik stoplar basit, torpido malzemelerinde o oyundaki dikiş, logo ve düğme zenginliği yok.
- İki kapılı araçlarda arkaya bakınca kapı arkasındaki direğin dibinde yaklaşık 1 cm'lik koyu, düzensiz bir çentik kalıyor.
- Rastgele araçlar tablodaki eski 224 stopu artık kullanmıyor, ama listeden elle takılabiliyorlar. Bunlardan 2651 denemenin 54'ünde stopun içindeki parçalar birbirine değiyor (önceki sürümde 49).
- Buradaki bütün görüntüler yazılımsal OpenGL ile alındı. Gerçek bir ekran kartında ve oyunun kendi Vulkan sahnesinde denenmedi.
- Benzerlik için gözle bakıldı: hiçbir ızgara, far imzası ya da arma bir markaya göre çizilmedi. Resmî bir tasarım tescili araması yapılmadı.
