# Karmaşık IPC Mekanizması

İşletim Sistemleri dersi için üç süreç arasında mesaj ileten bir C uygulaması geliştireceğiz. Başlangıç programı ortak derleme ortamını ve bayt sınırını doğrular.

`Ana süreç → pipe → İşçi A → shared memory → İşçi B → Unix domain socket → Ana süreç`

Paylaşılan bellek alanına erişim, süreçler arası iki POSIX semaforuyla düzenlenecek. Pipe ve socket çerçevelerinde veri uzunluğu ağ bayt sırasında 4 bayt olarak taşınacak. Çerçeve başlık dahil en fazla 1.000 bayt, veri en fazla 996 bayt olacak. Uygulama uzunluğu UTF-8 baytları üzerinden kontrol edecek.

## Ortamı hazırla

Ekip için referans ortam Ubuntu 24.04 LTS. macOS’te bir Ubuntu sanal makinesi, Windows’ta WSL 2 üzerinde Ubuntu kullanabilirsiniz.

```sh
sudo apt update
sudo apt install -y build-essential git
uname -s
gcc --version
make --version
```

`uname -s` çıktısı `Linux` olmalı. Ortak depoyu klonladıktan sonra deponun kökünde aşağıdaki komutları çalıştırın.

```sh
git rev-parse --short HEAD
make
./build/ipc-demo
```

Beklenen başlangıç çıktısı aşağıdaki gibidir.

```text
IPC başlangıç programı hazır. Çerçeve 1000 bayt, veri en çok 996 bayt.
```

`make clean` derlenen başlangıç programını kaldırır. Çıktı, IPC kanallarının geliştirilmesinden önce kullanılan derleme kontrolüdür.

## İlk geliştirme turu

1. Emir, Talha ve Erdem aynı commit’i Linux ortamında derleyip çalıştırır.
2. Herkes commit kimliğini ve gördüğü çıktıyı Trello’daki ortak Linux ortamı kartına ekler.
3. Ortamlar doğrulanınca üç kişiye birer geliştirme kartı açılır. Her kartta beklenen çıktı ve test ölçütü yazılır.
4. Bir başkası her kartın çıktısını kontrol eder. Üçü de tamamlandığında sonraki tur açılır.

Proje PDF’si ve akış görseli [OS Trello panosunda](https://trello.com/b/jKmoDGeo/os) yer alır.

## Tur 1 - Shared memory ve semaforlar

Bu modül İşçi A ile İşçi B arasındaki tek mesajlık alanı sağlar. Ana süreç
`ipc_shm_create` ile benzersiz bir POSIX shared memory nesnesi oluşturur;
`fork()` ile iki işçi aynı eşlemeyi devralır. `empty=1`, `ready=0` olarak
başlatılır. İki semaforun da `pshared` değeri 1'dir.

- `ipc_shm_send`: 1-996 veri baytı gönderir. Başlık ağ bayt sırasındadır.
- `ipc_shm_receive`: mesajı yerel tampona kopyalayıp boş alanı serbest bırakır;
  dönüş değeri veri baytı sayısıdır (hata: -1, EOF: 0). Tampon küçükse
  mesaj tüketilir ve `EMSGSIZE` döner. Sonlandırıcı bayt eklenmez.
- `ipc_shm_send_eof`: yalnızca shared memory için sıfır uzunluklu kapanış işareti.
- `ipc_shm_detach`: işçinin kendi eşlemesini kaldırır.
- `ipc_shm_destroy`: ana süreç, iki işçi çıktıktan sonra aynı nesne adıyla
  semaforları yok eder, eşlemeyi kaldırır ve nesne adını siler.

Bağımsız demo (pipe ve socket modüllerinden bağımsız):

```sh
make shm-demo
./build/ipc-shm-demo
```

Demo iki ayrı işçi süreci oluşturur. İşçi B okumadan önce bir saniye
bekler. İşçi A `abc` ve `XYZ` mesajlarını yollar; İşçi B sırayı ve içeriği
bayt bayt doğrular. PID'ler, kapanış ve kaynak temizliği ekranda görülür.

Sınır, UTF-8, kapanış ve yavaş okuyucu kontrolleri:

```sh
make test-shm
```

Bu turda `build/ipc-demo` başlangıç programı değiştirilmemiştir. Shared
memory modülü sonraki turda pipe ve socket modülleriyle birleştirilecektir.
