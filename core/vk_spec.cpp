// vk_spec.cpp - recipe parameters, quantization, .vveh v4 (backwards compatible with v2/v3), colour palettes
#include "vehgen.h"
#include "vk_form.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

namespace vg {

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static const char* E_FIN[] = {"Parlak", "Metalik", "İnci", "Mat", "Saten"};
static const char* E_RIMC[] = {"Fabrika", "Parlak siyah", "Gümüş", "Antrasit", "Bronz", "Beyaz", "Gövde rengi", "Altın", "Parlatılmış"};
static const char* E_CAL[] = {"Fabrika", "Kırmızı", "Sarı", "Turuncu", "Mavi", "Yeşil", "Siyah"};
static const char* E_BRIGHT[] = {"Krom", "Parlak siyah", "Saten siyah", "Füme krom", "Saten alüminyum"};
static const char* E_INT[] = {"Fabrika", "Siyah", "Konyak", "Bordo", "Krem", "Gri", "Lacivert"};
static const char* E_TRIM[] = {"Fabrika", "Saten siyah", "Parlak siyah", "Gövde rengi", "Antrasit karbon", "Alüminyum koruma"};

static const char* E_STYLE[] = {"Gövdenin kendi stili", "Sedan", "Fastback sedan", "Coupé / Muscle", "Orta motorlu", "Hatchback", "SUV / Crossover",
                                "Arazi", "Arkadan motorlu", "Station wagon", "Minibüs", "Pikap"};
static const char* E_DOORS[] = {"Stile göre", "2 kapı", "4 kapı"};
static const char* E_BUMPER[] = {"Tasarıma göre", "Tek parça", "Ayrı bant"};
static const char* E_PLATE[] = {"Yalnız arka", "Ön ve arka", "Yok"};
static const char* E_TWOTONE[] = {"Tek renk", "Üst gövde ikinci renk"};
static const char* E_WTRIM[] = {"Siyah", "Krom", "Gövde rengi"};
static const char* E_SKIRT[] = {"Stile göre", "Yok", "İnce", "Spor bıçak", "Arazi kaplaması", "Boru basamak"};
static const char* E_ARCH[] = {"Stile göre", "Yok", "Dar plastik", "Geniş düz", "Perçinli"};
static const char* E_STRIP[] = {"Yok", "Lastik çıta", "Krom çıta", "Geniş kaplama"};
static const char* E_VENT[] = {"Yok", "Panjur", "Krom çerçeveli", "Dikey yarık"};
static const char* E_RACK[] = {"Yok", "Tavan rayı", "Tavan sepeti"};
static const char* const E_NOSEFORM[] = {"Gövdeye Uygun", "Gaga", "Köpekbalığı", "Ok", "Küt", "Yuvarlak", "Alçak Geniş"};
static const char* const E_CABIN[] = {"Gövdeye Uygun", "Modern Lüks", "Spor", "Seksenler Sürücü Odaklı", "Dik ve Pratik", "Altmışlar Klasik", "Hiper", "Panoramik Dijital", "Doksanlar Kokpit", "Yalın Arazi"};
static const char* const E_SIDEFORM[] = {"Sade", "Keskin Hat", "Kama", "İçbükey", "Çift Hat", "Basamaklı Panel", "Ayrı Çamurluk", "Arazi Kaburgası", "Hava Kanalı", "Yükselen Hat", "Kırık Hat", "Etek Kaması", "Düz Omuz", "Kaslı Arka"};
static const char* E_SPARE[] = {"Yok", "Arka kapıda"};
static const char* E_TTRIM[] = {"Tasarımın", "Parlak siyah", "Krom", "Tabanca metali", "Karbon", "Gövde rengi"};
static const char* E_TLENS[] = {"Tasarımın", "Kırmızı", "Füme kırmızı", "Füme", "Şeffaf"};
static const char* E_ENGINE[] = {"Otomatik", "Sıralı 4", "Sıralı 6", "V6", "V8", "V12", "Boksör 6"};

#define C(id, lab, grp, mn, mx, df, unit, tip) {id, lab, grp, mn, mx, df, 0, nullptr, unit, tip}
#define E(id, lab, grp, df, arr, tip) {id, lab, grp, 0, float(sizeof(arr) / sizeof(arr[0]) - 1), df, int(sizeof(arr) / sizeof(arr[0])), arr, "", tip}
#define KB(id, lab, grp, code, tip) {id, lab, grp, 0, 255, 0, code, nullptr, "", tip}
#define R(id, lab, grp, tip) {id, lab, grp, -1.f, 1.f, 0, 0, nullptr, "", tip}

// Proportion ranges are widened over v2/v3 because the new self-adjusting automotive constraint
// solver couples track width, wheelhouse clearance, hood/fender profiles and pillar geometry.
static const ParamInfo kParams[P_COUNT] = {
    KB("body", "Gövde", "Gövde", -1, "Kütüphanedeki temel gövde arketipi"),
    C("front_overhang", "Ön çıkıntı", "Oranlar", -0.30f, 0.34f, 0, "%", "Ön aksın önünde kalan burun uzunluğu"),
    C("rear_overhang", "Arka çıkıntı", "Oranlar", -0.30f, 0.36f, 0, "%", "Arka aksın arkasında kalan kuyruk uzunluğu"),
    C("wheelbase", "Dingil mesafesi", "Oranlar", -0.20f, 0.24f, 0, "%", "Ön ve arka tekerlek merkezleri arası mesafe"),
    C("width", "Genişlik", "Oranlar", -0.11f, 0.14f, 0, "%", "Tekerlek iz genişliğiyle otomatik senkronlu gövde eni"),
    C("roof", "Tavan yüksekliği", "Oranlar", -0.17f, 0.20f, 0, "%", "Bel çizgisinin üstündeki kabin ve cam yüksekliği"),
    C("ride", "Sürüş yüksekliği", "Oranlar", -0.045f, 0.075f, 0, "m", "Tekerleklere göre gövde basıklığı / arazi yüksekliği"),
    KB("wheel", "Jant", "Tekerlek", -2, "Kütüphanedeki jant tasarımı"),
    C("rim_size", "Jant çapı", "Tekerlek", -0.10f, 0.18f, 0, "%", "Lastik dış çapı korunur; yanak kalınlaşır ya da incelir"),
    C("track", "Tekerlek dışa açıklığı", "Tekerlek", -0.012f, 0.020f, 0, "m", "Otomatik çamurluk hizasına ek ince ofset (stance)"),
    C("paint_r", "Boya R", "Renk", 0.f, 1.f, 0.55f, "", ""),
    C("paint_g", "Boya G", "Renk", 0.f, 1.f, 0.05f, "", ""),
    C("paint_b", "Boya B", "Renk", 0.f, 1.f, 0.04f, "", ""),
    E("finish", "Boya tipi", "Renk", 1, E_FIN, ""),
    E("rim_color", "Jant rengi", "Renk", 0, E_RIMC, ""),
    E("caliper", "Kaliper", "Renk", 0, E_CAL, ""),
    E("bright", "Krom süsler", "Renk", 0, E_BRIGHT, "Cam çıtaları, ızgara çerçevesi ve parlak detaylar"),
    C("glass_tint", "Cam koyuluğu", "Renk", 0.f, 1.f, 0.f, "", ""),
    E("interior", "Döşeme", "Renk", 0, E_INT, ""),
    E("body_trim", "Alt kaplama / Aero", "Renk", 0, E_TRIM, "Marşpiyel, dodik, splitter ve difüzör yüzeyi"),
    // Conformal modular part slots (enumCount = -(10 + ModSlot))
    KB("headlamp", "Far tasarımı", "Parçalar", -10, "Ön yüzeye otomatik oturan 3B çok katmanlı far modülü"),
    KB("grille", "Ön ızgara tasarımı", "Parçalar", -11, "Ön burun yuvasına uyumlu 3B ızgara modülü"),
    KB("bumper_f", "Ön tampon", "Parçalar", -12, "Hava girişleri, sis farları, dudak ve bantlar; boş kalan yere göre yerleşir"),
    KB("bumper_r", "Arka tampon", "Parçalar", -13, "Difüzör, egzoz çıkışları, reflektörler ve bantlar"),
    KB("taillamp", "Stop tasarımı", "Parçalar", -14, "Arka yüzeye otomatik oturan 3B stop modülü"),
    KB("hood_mod", "Kaput detayı / Scoop", "Parçalar", -15, "Kaput üstü hava girişi, çift scoop veya panjur"),
    KB("spoiler", "Arka spoyler / Kanat", "Parçalar", -16, "Bagaj ya da tavan üstü aerodinamik kanat"),
    KB("mirror", "Yan ayna tasarımı", "Parçalar", -17, "Kapıyla birlikte açılan yan ayna tipi"),
    // Region & silhouette shaping + conformal fascia layout sliders ([-1, 1], 0 = factory)
    R("nose_h", "Burun yüksekliği", "Burun", "Ön tampon ve kaput ucu birlikte kalkar ya da iner (çamurlukla kilitli)"),
    R("nose_w", "Burun genişliği", "Burun", "Ön tekerleğin önündeki burun daralır ya da genişler"),
    R("nose_rake", "Burun eğimi", "Burun", "Ön yüzü köpekbalığı burnu gibi öne ya da geriye yatırır"),
    R("hood_h", "Kaput yüksekliği", "Kaput", "Kaput ve çamurluk kedi yolu uyumlu yükselir ya da alçalır"),
    R("hood_dome", "Kaput kubbesi", "Kaput", "Kaputun orta güç kubbesi (power dome)"),
    R("ws_rake", "Ön cam eğimi", "Ön cam ve tavan", "Ön cam ve A sütunu birlikte yatar ya da dikleşir"),
    R("rw_rake", "Arka cam eğimi", "Arka cam", "Arka cam ve C sütunu birlikte yatar ya da dikleşir"),
    R("roof_crown", "Tavan kavisi", "Ön cam ve tavan", "Tavanın boyuna ve enine kubbe kavisi"),
    R("tumble", "Kabin daralması (Tumblehome)", "Ön cam ve tavan", "Yan camların yukarı doğru içe yatma açısı"),
    R("shoulder", "Omuz çizgisi (Tornado)", "Yanlar", "Bel çizgisi altındaki omuz ve arka kalça kaslanması"),
    R("sculpt", "Kapı oyuğu", "Yanlar", "Kapıların alt/orta yüzeyindeki ışık yakalayıcı iç bükeylik"),
    R("sill", "Marşpiyel yüksekliği", "Yanlar", "Kapı altındaki eşik/marşpiyel hattı"),
    R("flare_f", "Ön çamurluk şişkinliği", "Ön çamurluk", "Ön çamurluk kemeri dışa genişler (teker izi otomatik uyum sağlar)"),
    R("flare_r", "Arka çamurluk şişkinliği", "Arka çamurluk", "Arka çamurluk/kalça kemeri dışa genişler (teker izi otomatik uyum sağlar)"),
    R("deck_h", "Bagaj yüksekliği", "Bagaj ve kuyruk", "Arka bagaj/omuz yüksekliği"),
    R("tail_w", "Kuyruk genişliği", "Bagaj ve kuyruk", "Arka tekerleğin arkasındaki kuyruk genişliği"),
    R("tail_rake", "Kuyruk eğimi", "Bagaj ve kuyruk", "Arka panelin öne ya da geriye yatıklığı"),
    R("tail_lift", "Kuyruk alt yüksekliği", "Bagaj ve kuyruk", "Arka tampon çıkış açısı ve yüksekliği"),
    // Smart silhouette sliders
    R("dash_axle", "Kaput / Aks oranı (Dash-to-Axle)", "Oranlar", "A sütunu ve kabini geriye çekip arkadan itiş uzun kaput oranı verir"),
    R("roofline", "Tavan akışı (Sedan / Fastback)", "Arka cam", "Arka tavan ve C sütununu dik sedan ile akıcı fastback arasında dönüştürür"),
    R("rake", "Kama duruşu (Wedge eğimi)", "Oranlar", "Gövde bel hattına öne doğru sportif eğim verir"),
    R("plan_taper", "Üstten burun/kuyruk daralması", "Oranlar", "Üstten bakışta köşe daralması (wrap-around vs köşeli duruş)"),
    // Conformal fascia bay layout sliders (zero sheetmetal distortion!)
    R("head_y", "Far yüksekliği", "Farlar", "Farları kaportayı bozmadan ön yüzey boyunca yukarı/aşağı kaydırır"),
    R("head_size", "Far boyutu", "Farlar", "Far modülünü kaportayı şişirmeden büyütür ya da küçültür"),
    R("head_x", "Far açıklığı", "Farlar", "Farları ızgaraya yaklaştırır ya da çamurluk köşelerine açar"),
    R("head_slant", "Far kaş eğimi", "Farlar", "Farlara agresif içe/dışa eğim verir"),
    R("grille_w", "Izgara genişliği", "Burun", "Ön ızgarayı genişletir ya da daraltır (farlarla çakışmayı otomatik önler)"),
    R("grille_h", "Izgara yüksekliği", "Burun", "Ön ızgarayı dikeyde büyütür ya da inceltir"),
    R("grille_y", "Izgara dikey konumu", "Burun", "Ön ızgarayı burun üzerinde yukarı/aşağı kaydırır"),
    R("taill_y", "Stop yüksekliği", "Stoplar", "Stopları arka yüzey boyunca yukarı/aşağı kaydırır"),
    R("taill_size", "Stop boyutu", "Stoplar", "Stop modülünü arka yüzey üzerinde büyütür ya da küçültür"),
    R("taill_x", "Stop açıklığı", "Stoplar", "Stopları merkeze yaklaştırır ya da dış köşelere açar"),
    // runtime generated bodies
    E("style", "Gövde tipi", "Gövde tipi", 0, E_STYLE, "Gövdeden bağımsız araç sınıfı: oranlar, kapılar, bagaj ve kabin bu tipe göre kurulur"),
    E("doors", "Kapı sayısı", "Gövde tipi", 0, E_DOORS, ""),
    E("twotone", "İki renk", "Renk", 0, E_TWOTONE, "Bel çizgisinin üstü ikinci renge boyanır"),
    C("paint2_r", "İkinci boya R", "Renk", 0.f, 1.f, 0.90f, "", ""),
    C("paint2_g", "İkinci boya G", "Renk", 0.f, 1.f, 0.90f, "", ""),
    C("paint2_b", "İkinci boya B", "Renk", 0.f, 1.f, 0.88f, "", ""),
    C("tyre_d", "Lastik çapı", "Tekerlek", -0.20f, 0.20f, 0, "%", "Lastik dış çapı; davlumbaz, göbek ve oran sınırları birlikte değişir"),
    C("tyre_w", "Lastik genişliği", "Tekerlek", -0.30f, 0.30f, 0, "%", "Lastik taban genişliği"),
    R("box", "Köşeli / Yuvarlak", "Karakter", "Kesitleri, köşeleri ve tavan kenarlarını birlikte yuvarlar ya da keskinleştirir"),
    R("fender_f", "Ayrı ön çamurluk", "Karakter", "Ön çamurluk kaputun üstüne ayrı bir sırt olarak yükselir"),
    R("fender_r", "Arka kalça sırtı", "Karakter", "Arka tekerleğin üstünde omuz ayrı bir sırt olarak yükselir"),
    R("belt", "Bel çizgisi yüksekliği", "Karakter", "Kapı üst kenarı: gövde ile cam yüksekliğinin payı"),
    R("deck_len", "Bagaj / kasa uzunluğu", "Karakter", "Arka camın arkasındaki bagaj ya da pikap kasası"),
    R("nose_curve", "Burun kavisi", "Karakter", "Üstten bakışta ön yüzün yay derinliği"),
    R("tail_curve", "Kuyruk kavisi", "Karakter", "Üstten bakışta arka yüzün yay derinliği"),
    E("bumper_kind", "Tampon yapısı", "Parçalar", 0, E_BUMPER, "Tek parça tampon far ve ızgarayı çevreler; ayrı bant onların altında durur. İkisi de çarpışmada kopar"),
    R("intake", "Hava girişi boyutu", "Burun", "Ön tampondaki açıklıkların boyutu"),
    R("diffuser", "Difüzör ve egzoz boyutu", "Bagaj ve kuyruk", "Arka tampondaki açıklıkların boyutu"),
    E("plate", "Plaka", "Parçalar", 0, E_PLATE, "Kurgusal plaka levhası"),
    R("crease", "Omuz çizgisi", "Karakter", "Yan yüzeyde omuz altındaki keskin karakter çizgisi; -1 düz yüzey"),
    R("swage", "Alt kapı çizgisi", "Karakter", "Kapıların altında, eşiğin üstündeki keskin oyuk; -1 düz yüzey"),
    R("arch_spread", "Çamurluk geçişi", "Karakter", "-1 düz yan panelde dar ve gergin davlumbaz, +1 geniş kaslı kalça"),
    R("arch_lip", "Davlumbaz dudağı", "Karakter", "Tekerlek yuvasının kenarındaki kıvrık sac dudak"),
    R("c_pillar", "Arka sütun kalınlığı", "Karakter", "Yan camın arkasında kalan gövde rengi sütun"),
    R("dlo_kick", "Yan cam arka ucu", "Karakter", "-1 arka camla aynı yöne yatık, 0 dik, +1 yukarı doğru geriye uzanan sivri uç"),
    R("nose_drop", "Burun düşüşü", "Karakter", "Kaput tekerleğin üstünden sonra eğilip alçak bir burunda biter"),
    R("chin", "Çene girintisi", "Karakter", "Tamponun altı içeri kaçar; ön yüz havada durur"),
    C("side_intake", "Yan hava girişi", "Karakter", 0.f, 1.f, 0.f, "", "Kapının arkasında, arka tekerin önünde derinleşen hava girişi; ortadan motorlu araçların imzası"),
    E("window_trim", "Cam çıtası", "Parçalar", 0, E_WTRIM, "Yan camların çevresindeki çıta"),
    E("engine", "Motor", "Parçalar", 0, E_ENGINE, "Motor bölmesindeki motor; Otomatik, araç tipine uyanı seçer"),
    R("nose_edge", "Kaput ucu keskinliği", "Karakter", "-1 kaput yumuşakça buruna döner, +1 net kenar; far ve ızgara hemen altına oturur"),
    R("face", "Tampon işlemesi", "Karakter", "-1 düz tampon yüzeyi, +1 keskin raf ve ortanın yanında içeri çekilmiş köşeler"),
    R("hood_line", "Kaput çizgileri", "Karakter", "Kaputun iki yanından ızgaraya inen keskin çizgi; -1 düz kaput"),
    E("skirt", "Marşpiyel", "Parçalar", 0, E_SKIRT, "Kapıların altındaki eşik parçası"),
    E("arch_trim", "Davlumbaz kaplaması", "Parçalar", 0, E_ARCH, "Tekerlek yuvasının çevresindeki plastik çerçeve"),
    E("side_strip", "Yan çıta", "Parçalar", 0, E_STRIP, "Kapıların ortasından geçen koruma çıtası"),
    E("fender_vent", "Çamurluk çıkışı", "Parçalar", 0, E_VENT, "Ön tekerin arkasındaki hava çıkışı"),
    E("roof_rack", "Tavan taşıyıcı", "Parçalar", 0, E_RACK, ""),
    E("spare", "Yedek lastik", "Parçalar", 0, E_SPARE, "Bagaj kapağının dışında taşınan yedek lastik"),
    E("nose_form", "Burun yapısı", "Karakter", 0, E_NOSEFORM, "Burnun üstten ve yandan bütün yapısı: gaga, öne yatık köpekbalığı, ok, küt, yuvarlak, alçak ve geniş"),
    E("cabin", "İç mekân düzeni", "İç Mekân", 0, E_CABIN, "Göğüs, göstergeler, direksiyon ve orta konsolun bütün düzeni"),
    E("side_form", "Yan yüzey", "Karakter", 0, E_SIDEFORM, "Kapı ve çamurlukların preslenişi: keskin hat, kama, içbükey, çift hat, panel, ayrı çamurluk, arazi kaburgası, hava kanalı"),
    R("side_depth", "Yan yüzey derinliği", "Karakter", "Yan yüzeydeki presin derinliği; -1 belli belirsiz, +1 çok derin"),
    {"form", "Gövde kalıbı", "Gövde tipi", 0, 0, 0, FORM_COUNT, formNames(), "", "Çizilmiş gövde: yan silüet, plan, burun, kuyruk ve kabin kendi eğrilerinden gelir; bütün sürgüler bunun üstünde çalışır"},
    {"form_b", "Karışım kalıbı", "Gövde tipi", 0, 0, 0, FORM_COUNT, formNames(), "", "İlk kalıbın içine katılan ikinci kalıp: iki aracın hatlarından yeni bir araç çıkar"},
    C("form_mix", "Karışım oranı", "Gövde tipi", 0.f, 1.f, 0.f, "", "0 yalnız ilk kalıp, 1 yalnız ikinci kalıp; bütün hatlar birlikte yürür"),
    E("tail_trim", "Stop kasası", "Parçalar", 0, E_TTRIM, "Stopun çerçevesi ve iç tepsisi: tasarımın kendisi, parlak siyah, krom, tabanca metali, karbon ya da gövde rengi"),
    E("tail_lens", "Stop camı", "Parçalar", 0, E_TLENS, "Stopun camı: tasarımın kendisi, kırmızı, füme kırmızı, tam füme ya da şeffaf (ışıklar kendi renginde yanar)"),
    {"page", "Çizim", "Gövde tipi", 0, 0, 0, pageCount(), pageNames(), "", "Baştan sona tek tasarım olarak çizilmiş araç: gövde, ızgara, tampon, far ve stop birlikte. Yok seçilirse her şey tablolardan gelir"},
    {"hand", "El çizimi", "Gövde tipi", 0, 0, 0, handCount(), handNames(), "", "Yüzeyleri tek tek elle çizilmiş araç; boya, kaplama, jant, kaliper, döşeme ve cam tonu değişir, gövde sürgüleri onu değiştirmez"},
};
#undef C
#undef E
#undef KB
#undef R

const ParamInfo& paramInfo(int id) { return kParams[id]; }
int paramCount() { return P_COUNT; }

int modSlotParam(int slot) {
    if (slot < 0 || slot >= MS_COUNT) return -1;
    return P_HEADLAMP + slot;
}
int paramModSlot(int param) {
    if (param >= P_HEADLAMP && param < P_HEADLAMP + MS_COUNT) return param - P_HEADLAMP;
    return -1;
}

static bool centred(const ParamInfo& p) { return p.enumCount == 0 && p.minV == -p.maxV && p.defV == 0; }
static uint8_t quant(const ParamInfo& p, float v) {
    if (centred(p)) return uint8_t(std::lround(clampf(v / p.maxV, -1.f, 1.f) * 127.f + 128.f));   // 128 is exactly 0
    if (p.enumCount != 0) return uint8_t(clampf(std::round(v), 0.f, p.enumCount > 0 ? float(p.enumCount - 1) : 255.f));
    float n = clamp01((v - p.minV) / (p.maxV - p.minV));
    return uint8_t(std::lround(n * 255.f));
}

Spec::Spec() {
    for (int i = 0; i < P_COUNT; ++i) q[i] = quant(kParams[i], kParams[i].defV);
    std::memset(name, 0, sizeof(name));
    std::snprintf(name, sizeof(name), "Yeni araç");
}
float Spec::get(int id) const {
    const ParamInfo& p = kParams[id];
    if (p.enumCount != 0) return float(q[id]);
    if (centred(p)) return clampf((int(q[id]) - 128) / 127.f, -1.f, 1.f) * p.maxV;
    if (q[id] == quant(p, p.defV)) return p.defV;      // the factory setting is exact, whatever the range
    return p.minV + (p.maxV - p.minV) * (q[id] / 255.f);
}
int Spec::geti(int id) const { return int(q[id]); }
float Spec::norm(int id) const {
    const ParamInfo& p = kParams[id];
    if (p.enumCount != 0) return q[id] / 255.f;
    return clamp01((get(id) - p.minV) / (p.maxV - p.minV));
}
void Spec::set(int id, float v) { q[id] = quant(kParams[id], v); }
void Spec::seti(int id, int v) { q[id] = uint8_t(std::max(0, std::min(255, v))); }
void Spec::setNorm(int id, float n) {
    const ParamInfo& p = kParams[id];
    if (p.enumCount > 0) q[id] = uint8_t(clampf(std::round(n * (p.enumCount - 1)), 0, float(p.enumCount - 1)));
    else if (centred(p)) q[id] = quant(p, p.minV + (p.maxV - p.minV) * clamp01(n));
    else q[id] = uint8_t(std::lround(clamp01(n) * 255.f));
}

// ------------------------------------------------------------------ palettes (sRGB)
struct Pal { const char* name; float c[3]; };
static const Pal kRim[] = {{"Fabrika", {0, 0, 0}}, {"Parlak siyah", {0.03f, 0.03f, 0.035f}}, {"Gümüş", {0.78f, 0.79f, 0.80f}},
                           {"Antrasit", {0.22f, 0.23f, 0.24f}}, {"Bronz", {0.55f, 0.42f, 0.26f}}, {"Beyaz", {0.88f, 0.88f, 0.86f}},
                           {"Gövde rengi", {0, 0, 0}}, {"Altın", {0.78f, 0.60f, 0.28f}}, {"Parlatılmış", {0.92f, 0.92f, 0.92f}}};
static const Pal kCal[] = {{"Fabrika", {0, 0, 0}}, {"Kırmızı", {0.72f, 0.05f, 0.04f}}, {"Sarı", {0.95f, 0.72f, 0.05f}},
                           {"Turuncu", {0.95f, 0.38f, 0.05f}}, {"Mavi", {0.08f, 0.25f, 0.70f}}, {"Yeşil", {0.15f, 0.45f, 0.30f}},
                           {"Siyah", {0.03f, 0.03f, 0.035f}}};
static const Pal kInt[] = {{"Fabrika", {0, 0, 0}}, {"Siyah", {0.05f, 0.05f, 0.055f}}, {"Konyak", {0.42f, 0.22f, 0.11f}},
                           {"Bordo", {0.32f, 0.06f, 0.07f}}, {"Krem", {0.78f, 0.72f, 0.62f}}, {"Gri", {0.36f, 0.36f, 0.37f}},
                           {"Lacivert", {0.08f, 0.11f, 0.22f}}};
static const Pal kTrim[] = {{"Fabrika", {0, 0, 0}}, {"Saten siyah", {0.05f, 0.05f, 0.055f}}, {"Parlak siyah", {0.02f, 0.02f, 0.025f}},
                            {"Gövde rengi", {0, 0, 0}}, {"Antrasit karbon", {0.12f, 0.125f, 0.135f}}, {"Alüminyum koruma", {0.64f, 0.66f, 0.68f}}};
static const Pal* palette(int param, int* n) {
    switch (param) {
    case P_RIM_COLOR: *n = int(sizeof(kRim) / sizeof(kRim[0])); return kRim;
    case P_CALIPER: *n = int(sizeof(kCal) / sizeof(kCal[0])); return kCal;
    case P_INTERIOR: *n = int(sizeof(kInt) / sizeof(kInt[0])); return kInt;
    case P_BODY_TRIM: *n = int(sizeof(kTrim) / sizeof(kTrim[0])); return kTrim;
    default: *n = 0; return nullptr;
    }
}
int paletteCount(int param) { int n; palette(param, &n); return n; }
const char* paletteName(int param, int i) { int n; const Pal* p = palette(param, &n); return (p && i >= 0 && i < n) ? p[i].name : ""; }
void paletteColor(int param, int i, float srgb[3]) {
    int n; const Pal* p = palette(param, &n);
    for (int k = 0; k < 3; ++k) srgb[k] = (p && i >= 0 && i < n) ? p[i].c[k] : 0;
}
int finishCount() { return int(sizeof(E_FIN) / sizeof(E_FIN[0])); }
const char* finishName(int i) { return (i >= 0 && i < finishCount()) ? E_FIN[i] : ""; }

// ------------------------------------------------------------------ .vveh (v4, backwards compatible with v2 and v3)
static uint16_t crc16(const uint8_t* d, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= uint16_t(d[i]) << 8;
        for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1);
    }
    return c;
}
static const uint8_t kVersion = 6;
// the seven headlamp modules of v4 -> the closest far atölyesi template
static const uint8_t kV4Lamp[7] = {6, 0, 1, 9, 5, 8, 10};

// Legacy v3 had 41 params: 0..18 identical to v4's 0..18, and 19..40 were the 22 region sliders:
// P_NOSE_H..P_TAIL_LIFT (18 sliders) + P_HEAD_Y, P_HEAD_SIZE, P_TAILL_Y, P_TAILL_SIZE (4 sliders).
static int mapV3Param(int idx) {
    if (idx < 19) return idx;
    if (idx < 19 + 18) return P_NOSE_H + (idx - 19);
    if (idx == 37) return P_HEAD_Y;
    if (idx == 38) return P_HEAD_SIZE;
    if (idx == 39) return P_TAILL_Y;
    if (idx == 40) return P_TAILL_SIZE;
    return -1;
}

std::vector<uint8_t> saveSpec(const Spec& s) {
    std::vector<uint8_t> b = {'V', 'V', 'E', 'H', kVersion, uint8_t(P_COUNT)};
    b.insert(b.end(), s.q, s.q + P_COUNT);
    size_t nl = strnlen(s.name, sizeof(s.name) - 1);
    b.push_back(uint8_t(nl));
    b.insert(b.end(), s.name, s.name + nl);
    size_t ln = std::min<size_t>(s.lamp.size(), 65535);
    b.push_back(uint8_t(ln & 0xFF)); b.push_back(uint8_t(ln >> 8));
    b.insert(b.end(), s.lamp.begin(), s.lamp.begin() + ln);
    uint16_t c = crc16(b.data(), b.size());
    b.push_back(uint8_t(c & 0xFF));
    b.push_back(uint8_t(c >> 8));
    return b;
}
bool loadSpec(const uint8_t* d, size_t n, Spec& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    if (n < 9 || std::memcmp(d, "VVEH", 4) != 0) return fail("VVEH dosyası değil");
    uint16_t c = crc16(d, n - 2);
    if ((d[n - 2] | (d[n - 1] << 8)) != c) return fail("CRC hatası (dosya bozuk)");
    uint8_t ver = d[4];
    if (ver < 2) return fail("Bu dosya eski, formülle üretilen sürümden (v1); yeni kütüphaneyle açılamaz");
    if (ver > kVersion) return fail("Daha yeni bir sürümle kaydedilmiş");
    int cnt = d[5];
    if (size_t(6 + cnt + 1) > n - 2) return fail("Kısa dosya");
    Spec s;
    if (ver <= 3) {
        // v2 had 19 params (0..18), v3 had 41 params (remapped cleanly to v4 slots)
        for (int i = 0; i < cnt; ++i) {
            int dst = mapV3Param(i);
            if (dst < 0 || dst >= P_COUNT) continue;
            if (ver == 2 && (dst == P_FRONT_OH || dst == P_REAR_OH || dst == P_WHEELBASE || dst == P_WIDTH || dst == P_ROOF || dst == P_RIDE || dst == P_WHEEL_SIZE || dst == P_TRACK)) {
                // v2 had narrower slider ranges; preserve exact physical value!
                static const float v2Min[10] = {0, -0.15f, -0.15f, -0.08f, -0.05f, -0.08f, -0.03f, 0, 0.0f, 0.0f};
                static const float v2Max[10] = {0,  0.15f,  0.15f,  0.08f,  0.06f,  0.10f,  0.05f, 0, 0.10f, 0.015f};
                float phys = (dst <= P_RIDE && dst != P_RIDE)
                    ? ((int(d[6 + i]) - 128) / 127.f) * v2Max[dst]
                    : v2Min[dst] + (v2Max[dst] - v2Min[dst]) * (d[6 + i] / 255.f);
                s.set(dst, phys);
            } else if (ver == 3 && dst <= P_TRACK && dst != P_BODY && dst != P_WHEEL) {
                static const float v3Min[10] = {0, -0.15f, -0.15f, -0.08f, -0.05f, -0.08f, -0.03f, 0, 0.0f, 0.0f};
                static const float v3Max[10] = {0,  0.15f,  0.15f,  0.08f,  0.06f,  0.10f,  0.05f, 0, 0.10f, 0.015f};
                bool ctr = (v3Min[dst] == -v3Max[dst]);
                float phys = ctr ? clampf((int(d[6 + i]) - 128) / 127.f, -1.f, 1.f) * v3Max[dst]
                                 : v3Min[dst] + (v3Max[dst] - v3Min[dst]) * (d[6 + i] / 255.f);
                s.set(dst, phys);
            } else {
                s.q[dst] = d[6 + i];
            }
            if (kParams[dst].enumCount > 0 && s.q[dst] >= kParams[dst].enumCount)
                s.q[dst] = uint8_t(kParams[dst].enumCount - 1);
        }
    } else {
        for (int i = 0; i < cnt && i < P_COUNT; ++i) {
            s.q[i] = d[6 + i];
            if (kParams[i].enumCount > 0 && s.q[i] >= kParams[i].enumCount)
                s.q[i] = uint8_t(kParams[i].enumCount - 1);
        }
    }
    size_t nl = d[6 + cnt];
    if (6 + cnt + 1 + nl > n - 2) return fail("İsim alanı bozuk");
    std::memset(s.name, 0, sizeof(s.name));
    std::memcpy(s.name, d + 7 + cnt, std::min(nl, sizeof(s.name) - 1));
    if (ver == 4) {
        // v5 has wider proportion sliders: keep the metres, not the slider position
        static const struct { int p; float mn, mx; } v4r[] = {{P_FRONT_OH, -0.22f, 0.24f}, {P_REAR_OH, -0.22f, 0.26f}, {P_WHEELBASE, -0.14f, 0.16f},
                                                              {P_WIDTH, -0.08f, 0.10f}, {P_ROOF, -0.12f, 0.14f}, {P_WHEEL_SIZE, -0.06f, 0.14f}};
        for (auto& r : v4r) s.set(r.p, r.mn + (r.mx - r.mn) * (s.q[r.p] / 255.f));
    }
    if (ver <= 4)   // the shaping sliders reach further since v5 (the layout sliders of lamps and grille do not)
        for (int i = P_REGION_FIRST; i < P_HEAD_Y; ++i) s.q[i] = uint8_t(std::lround(128 + (int(s.q[i]) - 128) * (0.42f / 0.55f)));
    if (ver == 4) s.q[P_HEADLAMP] = kV4Lamp[std::min<int>(s.q[P_HEADLAMP], 6)];
    if (ver >= 5) {
        size_t at = 7 + cnt + nl;
        if (at + 2 > n - 2) return fail("Far alanı bozuk");
        size_t ln = d[at] | (size_t(d[at + 1]) << 8);
        if (at + 2 + ln > n - 2) return fail("Far alanı bozuk");
        s.lamp.assign(d + at + 2, d + at + 2 + ln);
    }
    out = s;
    return true;
}
bool saveSpecFile(const Spec& s, const char* path) {
    auto b = saveSpec(s);
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size();
    std::fclose(f);
    return ok;
}
bool loadSpecFile(const char* path, Spec& out, std::string* err) {
    FILE* f = std::fopen(path, "rb");
    if (!f) { if (err) *err = "Dosya açılamadı"; return false; }
    std::vector<uint8_t> b;
    uint8_t tmp[4096];
    size_t r;
    while ((r = std::fread(tmp, 1, sizeof(tmp), f)) > 0) b.insert(b.end(), tmp, tmp + r);
    std::fclose(f);
    return loadSpec(b.data(), b.size(), out, err);
}
std::string specToText(const Spec& s) {
    std::ostringstream o;
    o << "name=" << s.name << "\n";
    for (int i = 0; i < P_COUNT; ++i) {
        const ParamInfo& p = kParams[i];
        if (p.enumCount > 0) o << p.id << "=" << p.enumNames[s.geti(i)] << "\n";
        else if (p.enumCount < 0) o << p.id << "=" << s.geti(i) << "\n";
        else o << p.id << "=" << s.get(i) << "\n";
    }
    return o.str();
}

}  // namespace vg
