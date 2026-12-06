# Karar kaydı (decision log)

Projede alınan kararlar, gerekçeleri ve kimin verdiği. Yeni karar en alta
eklenir; bir karar değişirse eskisi silinmez, "Değiştirildi → #N" olarak
işaretlenir. Böylece neyin neden değiştiği her zaman görülür.

**Kim:** *Kullanıcı* = karar kullanıcıya ait. *Claude* = kullanıcı bu tür
kararları Claude'a bıraktı (bkz. #10).

## Alınan kararlar

| # | Tarih | Karar | Gerekçe | Kim | Durum |
|---|---|---|---|---|---|
| 1 | 2026-12-06 | Proje: evde bakılacak egzotik bir hayvan için habitat otomasyonu. Projeyi tek kişi (kullanıcı) yürütüyor. | Hem gerçek ihtiyaç hem Git/GitHub ve gömülü sistem pratiği | Kullanıcı | Geçerli |
| 2 | 2026-12-06 | Repo GitHub'da **private**: `dursunmelih/pet-care-automation`. Public'e geçiş, README olgunlaşınca ayrıca kararlaştırılacak. | Ev bilgisi (Wi-Fi, ev düzeni) içerebilir. Public'ten private'a dönüş, görülmüş içeriği geri almaz. | Claude, kullanıcı repo'yu açtı | Geçerli |
| 3 | 2026-12-06 | Commit'ler GitHub `noreply` adresiyle atılır: `340569381+dursunmelih@users.noreply.github.com` | Commit'ler profile bağlanır, gerçek email görünmez | Kullanıcı | Geçerli |
| 4 | 2026-12-06 | Repo hash algoritması **SHA-1** | Mevcut geçmiş SHA-1. SHA-256 repo'larıyla uyumsuz; araç desteği daha zayıf | Claude | Geçerli |
| 5 | 2026-12-06 | Yazılım önce donanımdan bağımsız yazılır ve **simülatörle** test edilir; donanım bir arayüz (HAL) arkasında durur | Hayvan ve donanım seçilmeden mantık test edilebilsin | Claude | Geçerli |
| 6 | 2026-12-06 | Belirsiz değerler `TODO(species)`, `TODO(hardware)`, `TODO(alerts)` ile etiketlenir | Hangi kararın neyi beklediği tek komutla görülsün: `git grep -n "TODO("` | Kullanıcı istedi | Geçerli |
| 7 | 2026-12-06 | Kurulum aşamalı yapılır: simülasyon → masa testi → sadece izleme → yedekli kontrol. Hayvan, 3. aşama stabil olduktan sonra gelir. (`docs/deployment.md`) | Canlı hayvan riski | Claude | Geçerli |
| 8 | 2026-12-06 | **Güvenlik kuralları:** sensör arızasında ısıtıcı kapanır ve alarm verilir; ısıtıcıya seri bağlı **bağımsız donanım termostatı** her zaman olur; 220V **elle kablolanmaz** (prize takılan cihazlar kullanılır); çıplak röle kartı sadece masada LED ile test edilir. | Yazılım, kapalı konumda takılı kalan bir röleyi kapatamaz (simülasyonla gösterildi) | Claude | Geçerli |
| 9 | 2026-12-06 | Her push'ta GitHub Actions testleri Linux ve Windows'ta çalıştırır. Cihaza yalnızca testleri geçen sürüm kurulur. | "Bende çalışıyordu" riskini önlemek | Claude | Geçerli |
| 10 | 2026-12-06 | **İş bölümü:** Kodlama, Git, alt agent kullanımı ve token optimizasyonu Claude'da. Para harcanan, geri alınması zor olan ve hayvanın bakımıyla ilgili kararlar kullanıcıda. | Kullanıcının isteği | Kullanıcı | Geçerli |
| 11 | 2026-12-06 | Denetleyici kart: **ESP32**. Hedef: olabildiğince ekonomik. | Ucuz, Wi-Fi'li, yaygın | Kullanıcı | Geçerli |
| 12 | 2026-12-06 | Dil: **C**. Kontrol çekirdeği saf C99; sensör kütüphanelerini kullanan donanım katmanı ileride Arduino C++. Python sürümü, C sürümü doğrulanana kadar referans olarak kalır. | Uzun süre kesintisiz çalışma, olgun sensör kütüphaneleri. C çekirdek hem Arduino hem ESP-IDF'ten çağrılabilir. | Kullanıcı (C); Claude (C99 + Arduino ayrımı) | Geçerli. C çekirdeği `main`'de (bkz. #15) |
| 13 | 2026-12-06 | Hayvan: **yılan**. Akvaryum değil terrarium olacak. | Kullanıcının seçimi | Kullanıcı | Geçerli |
| 14 | 2026-12-06 | Yılan için **otomatik yemleme yok**; yemleme modülü besleme hatırlatıcısı ve kaydına dönüşecek. **Filtre izleme kapalı.** **En az iki sıcaklık ölçüm noktası** (sıcak ve serin taraf). | Yılanlar seyrek ve bütün avla (dondurulup çözdürülmüş) beslenir; terrariumda filtre yok; bakım kaynakları sıcaklık eğimi (gradient) ister | Claude, #13'ün sonucu | Geçerli. Kodda henüz uygulanmadı |
| 15 | 2026-12-06 | C çekirdeği `main`'e alındı: `c/` klasörü, 58 test (Unity v2.6.1 repo'ya dahil edildi, CI internet gerektirmesin diye). Python sürümü **referans** olarak kalır; CI her push'ta iki simülatörün çıktısını byte byte karşılaştırır (`c/tools/parity.sh`). Python, C'ye özgü olmayan bir davranış değişikliğinde önce güncellenir. | Davranışın iki dilde aynı kaldığını otomatik kanıtlamak | Claude | Geçerli |
| 16 | 2026-12-06 | Parça listesi ve seçim gerekçeleri Git'te (`docs/hardware.md`); fiyatlar orada yalnızca **tarihli fotoğraf**. Gerçek alımlar ve ödenen tutarlar Git dışında, alışveriş takip tablosunda. | Fiyatlar hızla eskir; harcama bilgisi repo public olursa açığa çıkmasın | Claude | Geçerli |
| 17 | 2026-12-06 | Claude'un donanım kapsamı yalnızca **elektrik/elektronik** parçalar (ESP32, sensörler, kablolar, ısıtıcı, termostat, akıllı priz, termometreler). Terrarium, dal, zemin, saklanma yerleri gibi yaşam alanı malzemeleri kullanıcıda; takip tablosundan çıkarıldı. | Kullanıcının isteği; bütçe kontrolü | Kullanıcı | Geçerli |

## Bekleyen kararlar (kullanıcıda)

| Konu | Öneri | Not |
|---|---|---|
| Tür | **Corn snake** (*Pantherophis guttatus*) | CITES dışı; geniş nem toleransı; yetişkinde gece ısıtma çoğunlukla gerekmez. Ball python CITES App. II ve gece %80–100 nem ister. 15–25 yıllık ömür. |
| Acil eşikler | Sıcak taraf hava > **35 °C** → kritik alarm + ısıtıcı kapalı; herhangi bir nokta < **18 °C** → kritik alarm | Corn snake için yayımlanmış bir sınır yok. Kaynaklardaki uç değerlerden türetildi (VCA, Merck). |
| Yasal durum | Satın almadan önce DKMP İstanbul Şube Müdürlüğü'ne yazılı soru: corn snake için bulundurma belgesi gerekiyor mu? | Satıcıdan DKMP yaban hayvanı satış ruhsatı ve fatura istenecek |
| Masa prototipi alımı | Direnc.net, ≈ 753,58 TL: ESP32-C3 Mini, SHT30, 3× DS18B20, röle kartı, buzzer, breadboard, jumper kablolar (`docs/hardware.md`) | Röle kartı 220V'a bağlanmaz |
| 220V güvenli kurulum | Masa testi bittikten sonra kararlaştırılacak | Aday: Sonoff THR316 + prizli yedek termostat. TL fiyatı doğrulanmadı. |
| Repo'nun public olması | README ve proje olgunlaşınca | |
