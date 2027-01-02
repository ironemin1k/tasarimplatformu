# Işık: araba kendi önünde durduğunu bilir

![Eski hızlı görüntü, yeni hızlı görüntü, gerçek ışık](qa/cetonia/isik.jpg)

Bir arabayı oyuncak gibi gösteren şey çoğu zaman üçgen değil ışıktır: ızgaranın içi, çamurluğun altı ve kapı aralığı gökyüzünü yansıtırsa parlar, oysa orada araba kendi önünü kapatır. Modül bunu üç yoldan çözer.

| | Nerede | Bedeli |
|---|---|---|
| **Gerçek ışık** (`vk_trace`) | stüdyodaki düğme, fotoğraflar, çizimi denetlemek | işlemcide, resim başına saniyeler |
| **Açıklık** (`carOpenness` + `vk_light_glsl.h`) | stüdyonun hızlı görüntüsü ve oyun | köşe başına 4 bayt, araba başına bir kez hesap |
| **Tek ışın** (`lightRayGLSL`) | ışın izleme donanımı olan bilgisayarda oyun | piksel başına bir ışın |

## 1. Stüdyoda

- **Gerçek ışık** düğmesi (altta): resim ışın ışın hesaplanır. Kamera durunca başlar, birkaç saniyede netleşir, kamera kımıldayınca hızlı görüntüye döner. Ekran kartı kullanmaz.
- Düğme açıkken **Fotoğraf** da böyle çekilir (1920 × 1080, 192 geçiş); dört çekirdekte birkaç dakika sürer, stüdyo bu sırada kullanılabilir.
- Hızlı görüntü, araba ekrana geldikten sonra arka planda açıklığını hesaplar; bu sırada stüdyo kullanılabilir; 7-15 saniye sonra ızgara, çamurluk içi ve kabin yerine oturur.

## 2. Oyuna bağlama (Vulkan)

Çalışan örnek: `sample/vulkan_sample.cpp`, `sample/shaders/vehicle.vert`, `vehicle.frag`.

### Yüklerken, araba tarifi başına bir kez

```cpp
#include "vk_trace.h"
vg::CarOpenness kapali = vg::carOpenness(mesh);            // parts, wheel, wheelRear: mesh ile aynı sıra, köşe başına 4 bayt
vg::TracePose p; p.doors = p.hood = p.trunk = 1;
vg::CarOpenness acik = vg::carOpenness(mesh, p);           // yalnız kapısı, kaputu açılan araba için
```

Arka plan iş parçacığında çağır. Aynı tariften gelen bütün arabalar aynı tamponu paylaşır; diske de yazılabilir. Süreler dört çekirdekli bulut makinesinde: LOD0 6,7 sn, LOD1 3,4 sn, LOD2 1,4 sn; ışın sayısı yarıya inerse süre de yarıya iner. Yükleme ekranında ya da derleme sırasında bir kez hesaplayıp dosyaya yazmak en iyisi.
Tamponu ayrı bir köşe akışı olarak bağla: `VK_FORMAT_R8G8B8A8_UNORM`, adım 4.

### Köşe gölgelendiricisi

```glsl
layout(location = 6) in vec4 acik0;      // kapalı araba
layout(location = 7) in vec4 acik1;      // her yeri açık araba; hiç açılmayan arabada gerekmez
vec4 o = mix(acik0, acik1, kapiNeKadarAcik);
vOpen = vec4(o.x, mat3(model) * (o.yzw * 2.0 - 1.0));
```

### Parça gölgelendiricisi

`vg::lightFragmentGLSL()` metnini gölgelendiricinin başına koy ya da satırları kopyala; uniform istemez.

```glsl
gokIsigi *= vgBounce(vOpen.x, renk * (1.0 - metallik));                        // ortam ışığı
float s = vgSeen(vOpen.x, vOpen.yzw, R, puruz);                                 // yansımanın ne kadarı dışarıdan geliyor
yansima = mix(vgOwn(gokIsigi, govdeRengi), yansima, s);                        // vernik için aynı iki satır, verniğin pürüzüyle
```

Ekran uzayı örtme (SSAO) varsa etkisini yarıya indir, yoksa aynı gölge iki kez sayılır.

### Far ve stop mercekleri

Adı `Lens_` ile başlayan malzemeler (`Lens_Clear`, `Lens_Red`) levha değil, dolu camdır. Oyun onları düz cam gibi çizerse mercek boş görünür:

```glsl
vec3 yon; float gecen = vgLens(N, V, yon);                                      // ışık girişte ve çıkışta kırılır, çevre ters durur
vec3 isik = cevre(R) * F + cevre(yon) * camRengi * gecen * 0.55;               // arkasındaki ışık kaynağı kalan payla karışır
```

### Işın izleme varsa

`vg::lightRayGLSL()` (GL_EXT_ray_query) koni yerine tek gerçek ışın verir: pürüzü 0,3'ün altında olan boya, cam ve kromda `s = min(s, vgSeenRay(...))`. Camlar hızlandırma yapısına konmaz.

## 3. Yeni malzemeler

| Ad | Ne | Oyunda |
|---|---|---|
| `Lens_Clear`, `Lens_Red`, `Lens_Amber`; yanan parçada `Lens_Red_Tail`, `Lens_Amber_Turn`, `Lens_Clear_Reverse` | dolu cam mercek | yukarıdaki satırlar |
| `Brake_Disc_Ceramic` | karbon seramik disk, delikleri gerçek | `detailKind` deseni verir |
| `Rim_Titan`, `Titan`, `Titan_Saman`, `Titan_Mavi` | titan; ısı görmüş boruda saman sarısı ve mavi | düz metal |
| `Engine_Crackle` | buruşuk motor boyası | `detailKind` deseni verir |
| `Heat_Foil_Gold` | altın ısı folyosu | `detailKind` deseni verir |
| `Lamp_Mirror` | klasik farın çanak aynası | düz metal, pürüz 0,17 |
| `Seat_Kazayagi` | kazayağı kumaş | `detailKind` deseni verir (`DK_HOUND`) |
| `Hose_Braid`, `Spring_Paint`, `Lamp_Chip` | örgülü hortum, yay boyası, led çipi | düz |
| `Dash_Perlaj` | perlaj: parlak metale dizi dizi taşlanmış üst üste yuvarlaklar | `detailKind` deseni verir (`DK_PERL`, 30) |
| `Emaye_*`, `Bakir`, `Pirinc`, `Blok_Gri` | Falena'nın sayfasında tanımlı: emaye, bakır, pirinç, motor boyası | düz |

### Lastik, disk, karbon ve kalıp plastik

Dördü de baştan yapıldı. Lastik ve diskte desen hesapla kurulur, üstüne gerçek taramanın ince dokusu biner: kauçuk (`rubber_tiles`) ve aşınmış çelik (`blue_metal_plate`). Plastik doğrudan taramadan gelir; karbon bütünüyle hesaptır. Taramalar Poly Haven'dan, CC0; yeni `valtorre.vkit` içinde gelir, arabalar ve tarifler değişmez.

| | Eskiden | Şimdi |
|---|---|---|
| Lastik | tek renk siyah, düzgün çizgiler | yanakta kalıp halkaları, kesilmiş hava memeleri ve kauçuğun kahverengimsi solukluğu; omuzda sürtünme, sırtta yolun grileştirdiği yüzey |
| Fren diski | düzgün halkalar | balatanın parlattığı yol, değmediği kenarda pas, hafif mavi ısı izi, pahlı delikler, gerçek çizik |
| Karbon | bir karoda 4 demet, hepsi aynı | 16 demet; her demetin gerginliği ve parıltısı biraz başka, köşelerinde iğne deliği |
| Kalıp plastik | taranmış deri | kalıbın aşındırılmış ince tanesi, taranmış |

Oyunun gölgelendiricisi `detailKind` değerlerine bakıyorsa iki yenisini tanımalı:

```glsl
bool lastik = detailKind == 5 || detailKind == 29;      // 29 (DK_TREAD): olukları ağda kesilmiş lastik; v 0..0.5 yanak, 0.5..1 sırt, eskisi gibi
// 30 (DK_PERL): perlaj; normal ve pürüz dokudan gelir; parlamayı taşlama yönünde uzatmak istersen anizotropi 0,9
```

Karbonun deseni bir karoda artık 4 değil 16 demet taşır. Desen dokusunu çekirdekten alan (`detailTexture(tür)`) bir oyunda yapılacak bir şey yoktur; kendi karbon dokusunu kullanan oyun döşemeyi buna göre ayarlamalı.

Tanımadığı bir malzeme gelirse oyun yine `Material` içindeki renk, metallik ve pürüzü kullanabilir.

Toz, çamur, fren tozu ve çizik ayrı bir katmandır: [yasanmislik.md](yasanmislik.md).

## Sınırları

- Açıklık köşe başınadır: arabanın kendi üstündeki keskin yansımayı (aynanın kapıda görünmesi gibi) yalnız gerçek ışık ve tek ışın verir.
- Ezik araba, sağlam arabanın açıklığını yarı gücüyle kullanır; kopan parçanın altı yoksa kararırdı.
- Tekerin açıklığı yalnız kendisi içindir (teker döner); davlumbazın gölgesi oyunun kendi gölgesinden gelir.
