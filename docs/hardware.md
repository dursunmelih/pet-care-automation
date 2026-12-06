# Donanım

Hangi parça, neden, hangi aşamada. Fiyatlar **06.12.2026 tarihli bir
fotoğraftır**; karşılaştırma içindir, güncel değildir. Gerçek alımlar ve
ödenen tutarlar Git dışında, alışveriş takip tablosunda tutulur.

Kararlar ve bekleyenler: `docs/decisions.md`. Kurulum aşamaları:
`docs/deployment.md`.

## Güvenlik ilkeleri (değişmez)

1. **220V elle kablolanmaz.** Isıtıcı ve diğer şebeke cihazları yalnızca
   prize takılan cihazlarla anahtarlanır.
2. **Asıl ısı kontrolü bağımsız bir donanım termostatındadır.** ESP32 ve
   akıllı priz bunun önünde **ikinci kesici**dir. Sıralama:
   `duvar prizi → akıllı priz (ESP32 kontrolünde) → prize takılan termostat → ısıtıcı`
3. Çıplak röle kartı yalnızca masada, LED ile test için kullanılır.
4. Isıtıcı, yılanın temas edemeyeceği yerde durur (terrariumun tel üst
   kapağının üstünde).
5. Isıtıcı taşı (heat rock) kullanılmaz.

## Aşama 1: Masa prototipi (220V yok)

| Parça | Neden | Fiyat (TL) | Kaynak |
|---|---|---|---|
| ESP32-C3 Mini (4MB, USB-C) | En ucuz ESP32; Arduino ve ESP-IDF destekli | 179,41 | [Direnc](https://www.direnc.net/esp32-c3-mini-wifi-bluetooth-board) |
| SHT30 sıcaklık-nem modülü (I2C) | Yüksek nemde DHT22'den daha kararlı (DHT22'ler nemli ortamda aylar içinde bozulabiliyor) | 175,95 | [Direnc](https://www.direnc.net/sht30-sicaklik-ve-nem-sensoru-modulu-i2c) |
| DS18B20 su geçirmez prob ×3 | Sıcak taraf zemini, serin taraf zemini, ısıtıcı altı. Tek kablo (1-Wire) üzerinde birden çok sensör | 3 × 59,98 | [Direnc](https://www.direnc.net/ds18b20-sicaklik-sensoru-su-gecirmez) |
| 5V 1 kanal röle kartı | **Sadece LED ile test.** Şebekeye bağlanmaz. | 47,74 | [Direnc](https://www.direnc.net/5v-1-kanal-role-karti) |
| 12 mm aktif buzzer | Yerel sesli alarm | 7,74 | [Direnc](https://www.direnc.net/12mm-aktif-buzzer-5v-12v-devreli) |
| Breadboard 830 | Lehimsiz devre | 59,98 | [Direnc](https://www.direnc.net/tekli-breadboard) |
| Jumper kablo dişi-erkek ×40 | | 51,41 | [Direnc](https://www.direnc.net/40-adet-disi-erkek-jumper-20cm-1) |
| Jumper kablo erkek-erkek ×40 | | 51,41 | [Direnc](https://www.direnc.net/40-adet-erkek-erkek-jumper-20cm) |
| **Toplam** | | **≈ 753,58** | |

Ayrıca gereken (evde olduğu varsayıldı): telefon şarj adaptörü ve **veri
taşıyan** USB-C kablo. Yalnızca şarj eden kablo ile karta kod yüklenemez.

Teknik notlar:
- DS18B20'ler için 1-Wire hattında 4,7 kΩ pull-up direnci gerekir (bazı
  problu modüllerde dahili olabilir). TODO(hardware): alınan probta kontrol et.
- Buzzer 3,3V ile zayıf ötebilir; gerekirse NPN transistörle sürülür.
- ESP32-C3'te GPIO sayısı sınırlıdır; bu sensör seti için yeterli.

## Aşama 2–3: Terrarium ve güvenli ısıtma

TODO(species): Tür onaylanınca (öneri: corn snake) listeyi kesinleştir.

| Parça | Neden | Fiyat (TL) | Kaynak |
|---|---|---|---|
| Terrarium 120×60×60 (ya da 120×60×45), kilitli ön kapı, tel üst kapak | Yetişkin corn snake/ball python için kaynakların önerdiği minimum | Yeni: 34.000–47.000. **Önce ikinci el aranacak.** | [ozelyem](https://www.ozelyem.com/exo-terra-ex-vista-120-xl-terraryum-120x60x60-c) |
| Seramik ısıtıcı (CHE) 100 W, E27 | Işık vermez → ucuz on/off termostatla güvenle çalışır | 614,90 | [Hepsiburada](https://www.hepsiburada.com/canda-teraryum-surungen-seramik-isitici-lamba-kizilotesi-ampul-100w-e27-pm-HBC00000XK8ON) |
| CHE için fişli, porselen duylu reflektör kubbe | Isıtıcıyı tel kapağın üstünde tutar | **Bulunamadı** — TODO(hardware) | |
| Prize takılan problu termostat (on/off, 16 A) | **Asıl ısı kontrolü** (bağımsız donanım) | 889,90 | [Hepsiburada (Ketotek)](https://www.hepsiburada.com/ketotek-dijital-termostat-priz-termostatik-sicaklik-kontrol-fisi-220v-sonda-ile-icin-isitici-fan-sera-inkubator-surungen-pm-HBC0000I1LPPH) |
| Akıllı priz (Sonoff S60, 16 A) | ESP32'nin ikinci kesici olarak ısıtıcıyı kesebilmesi | 603,58 | [Hepsiburada](https://www.hepsiburada.com/sonoff-s60-akilli-priz-pm-HBC00008TK7NB) |
| Problu dijital termometre ×2 | Sistemden bağımsız kontrol (sıcak/serin taraf) | 2 × 389 | Hepsiburada (HTC-2) |
| IR termometre | Zemin sıcaklığını elle kontrol | 629 | Hepsiburada (TP-IR101) |
| Zemin (cocopeat / coco husk), 2 saklanma yeri, nemli saklanma yeri için yosun, su kabı, dal | Yaşam alanı | ≈ 2.800 | `decisions.md` araştırmaları |

Açık sorular:
- TODO(hardware): ESP32'nin akıllı prizi nasıl keseceği. Sonoff S60'ın
  yerel (LAN) kontrolü doğrulanmadı. Alternatif: Sonoff THR316 (ESP32 +
  16A röle + sensör girişi, kapalı kutu; resmi mağazada 13,49 $ + THS01
  sensör 5,99 $; TL fiyatı doğrulanmadı).
- TODO(hardware): Dimming/pulse termostat Türkiye'de bulunamadı; bu yüzden
  ışık veren ısıtıcılar (halojen, deep heat projector) yerine CHE seçildi.
- UVB aydınlatma: kaynaklar ayrışıyor (ReptiFiles önerir, VCA belirsiz
  der). TODO(species): karar ver.

## Bilerek seçilmeyenler

| Parça | Neden |
|---|---|
| DHT22 | Yüksek nemde kısa ömür |
| SSR (solid-state relay) kartı | Çoğunlukla kapalı konumda bozulur; çıplak 220V |
| STC-1000 / XH-W3001 termostat modülleri | Elle 220V kablolama gerektirir |
| 250 W kümes/infrared ampulleri | Bu terrarium için çok güçlü |
| Otomatik yemleme makinesi | Yılanlar elle, dondurulup çözdürülmüş avla beslenir |
| Filtre ve akış sensörü | Terrariumda gerekmez |
