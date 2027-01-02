# Yaşanmışlık: araba kullanılmış görünsün

![Aynı araba: tertemiz, kullanılmış, tozlu](qa/bracco/yasanmislik.jpg)

Hiç kirlenmeyen bir araba, boyası ne kadar iyi olursa olsun oyuncak gibi durur. Bu katman arabanın nerede kirleneceğini ve nerede aşınacağını arabanın kendi biçiminden bulur; ne kadar kirli olduğu ise her karede verilen dört sayıdır. Garajdaki bütün arabalarda ve rastgele arabalarda çalışır, resim dosyası istemez.

| Ne | Nerede birikir |
|---|---|
| **toz** | yukarı bakan yüzeyler, arabanın arkasındaki durgun hava, motor bölmesi, kabinde torpidonun üstü |
| **yol** | etek boyunca, her tekerin arkasında yelpaze biçiminde, dik kuyruğun alt yarısı; jantta fren tozu |
| **çizik** | vernikte yıkama izleri: aynadaki yansımanın çevresinde yumuşak bir hale |
| **taş izi** | rüzgârı karşılayan yerler: tampon, kaputun burnu, teker önleri |
| **cam** | silecek yayının dışında toz, yayın kenarında birikmiş çizgi; arka camda arka silecek varsa onun yayı |

## 1. Stüdyoda

Alttaki şeritte **Yaşanmışlık** kaydırıcısı: yok, kullanılmış, tozlu, kirli. **Gerçek ışık** görüntüsü ve **Fotoğraf** da aynı değeri kullanır. Komut satırında `--yas 0..1`, resim aracında (`trace_shot`) `--life 0..1`.

Yanındaki **Çamur** kaydırıcısı kalınlığı olan çamuru serer (aşağıda, bölüm 4). Komut satırında `--camur 0..1`, resim aracında `--mud 0..1` ve `--wet 0..1`.

## 2. Oyuna bağlama (Vulkan)

### Yüklerken, araba tarifi başına bir kez

```cpp
#include "vk_life.h"
vg::CarLife izler = vg::carLife(mesh);      // parts, wheel, wheelRear: mesh ile aynı sıra, köşe başına 4 bayt; izler.wipes: silecek yayları (en çok 4)
```

LOD0'da 20-40 milisaniye sürer. Tamponu açıklık gibi ayrı bir köşe akışı olarak bağla: `VK_FORMAT_R8G8B8A8_UNORM`, adım 4.

### Her karede

```cpp
vg::LifeAmount n = vg::livedIn(k);          // k 0..1; ya da dört sayıyı kendin ver
// uLife = {n.dust, n.road, n.swirl, n.chip}
// uWipe[i] = izler.wipes[i]   (on altı float, olduğu gibi bir mat4)
```

### Gölgelendirici

`vg::lifeFragmentGLSL()` metnini parça gölgelendiricisinin başına koy; başka hiçbir şeye dayanmaz.

```glsl
// köşe:   vLife = aLife;   vO = aPos;   vON = aNormal;      (parçanın kendi uzayı: araba dönünce kir kaymaz)
vec4 u = vLife * uLife;
if (dot(u, vec4(1.0)) > 0.004)
    vgLife(u, vO, vON, vernikli, tekerParcasi, renk, metallik, puruz, vernik, vernikPuruz, pul);
// cam:
float f = vgLifeGlass(u.x + 0.7 * u.y, vO, arkaCam, uWipe, silecekSayisi);
// f kadarını vec3(0.30, 0.27, 0.22) renginde mat bir yüzey gibi camın üstüne ser, geçirgenliği (1 - f) ile çarp
```

- `vernikli`: gövde boyası; taş izi yalnız orada çıkar.
- `tekerParcasi`: dönen teker ve kaliper; kir orada fren tozunun koyu rengini alır.
- `arkaCam`: bagaj kapağının parçaları.

## 3. Oyunda büyütmek

Hesap bir kez yapılır; araba kirlenirken yalnız dört sayı değişir.

| Sayı | Ne büyütür | Ne sıfırlar |
|---|---|---|
| `dust` | kuru yolda kilometre, toprak yolda çok daha hızlı | yıkama, yağmur (yarıya) |
| `road` | ıslak ve toprak yolda kilometre | yıkama |
| `swirl` | her yıkamada biraz | pasta cila |
| `chip` | yüksek hızda kilometre, çakıl | yeniden boyama |

Bağ kurulan bir arabada `swirl` ve `chip` değerlerini kayıtla birlikte tut: araba oyuncuyla birlikte yaşlanır.

## 4. Kalın çamur

![Kalınlığı olan çamur: kabuk, sıçrayan damlalar, kenarın gölgesi](qa/sparviero/camur.jpg)

Yukarıdaki katman çamurun rengini verir, kalınlığını vermez. `vk_mud.h` gerçek bir kabuk örer: tekerin savurduğu yerde ve etek boyunca 6-7 milimetreye kadar kabarır, uzaklaştıkça adalara ve damlalara dağılır, kenarı gövdeye gölge düşürür. Hangi arabada nereye ne kadar yapışacağını o arabanın biçiminden bulur; bütün arabalarda ve rastgele arabalarda çalışır.

```cpp
#include "vk_mud.h"
vg::MudOptions c; c.amount = .6f; c.wet = .35f; c.lod = lod; c.seed = gun;      // gun: başka gün, başka sıçrama
vg::layMud(mesh, c);      // assemble()'dan sonra, carLife() ve carOpenness()'tan önce
...
vg::washed(mesh);         // yıkama: mesh eski hâline birebir döner
```

- Kabuk her parçanın kendi üçgenlerine bir malzeme (`Mud`) olarak eklenir. Bu yüzden kapıyla açılır, tekerle döner, çarpmada sacla birlikte bükülür; oyunun çizicisinde yeni bir şey gerekmez.
- `wet` 0 kuru ve açık renk, 1 ıslak ve parlak.
- Bir araba LOD0'da 2-5 saniyede, LOD1'de 1-2 saniyede, uzak hâllerde yarım saniyenin altında serilir. Yükleme sırasında ya da arka planda yapılmalı; çamur arttıkça her karede değil, birkaç basamakta (.2, .45, .7 gibi) yenilenmeli.
- Ek üçgen: LOD0'da 140-220 bin, LOD1'de 40-65 bin, LOD3'te 5-9 bin. Üst sınır `most` ile kısılır.
- Çamur üstündeyken `road` en az .3 olsun; yoksa kabuk tertemiz boyanın üstünde durur.

Sınaması `mudtest`: kabuk sacın üstünde mi, iki kez aynı mı çıkıyor, arabanın geri kalanı değişiyor mu, yıkanınca iz kalıyor mu.

## Bedeli

Köşe başına 4 bayt, piksel başına on kadar gürültü okuması; `uLife` sıfırsa hiç. Pikselden ince olan her şey ortalamasına söner, uzakta titremez.

## Sınırları

- Kabuk kurudukça çatlayıp dökülmez; miktar değişince yeniden serilir.
- Çamur camlara ve farlara yapışmaz, orada yalnız toz var.
- Damla ve su yolu yok: yağmur ayrı bir iştir.
- Kabinde yalnız toz var; deri kırışığı ve direksiyon parlaması yok.
- Gerçek ekran kartında ve oyunda denenmedi.
