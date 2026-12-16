# Karmaşık IPC Mekanizması

Bu C uygulaması Linux üzerinde üç süreçle çalışır. Ana süreç her geçerli girdi satırını İşçi A’ya yollar. İşçi A veriyi paylaşılan belleğe aktarır. İşçi B okuduğu bayt sayısını Unix soketi üzerinden ana sürece bildirir.

`Ana süreç → pipe → İşçi A → shared memory → İşçi B → Unix domain socket → Ana süreç`

## Ubuntu 24.04 üzerinde çalıştırma

Depo kökünde aşağıdaki komutları çalıştırın. Derleme için GCC ve Make, testler için ayrıca Bash, Python 3 ve GNU coreutils gerekir.

```sh
sudo apt update
sudo apt install -y build-essential git python3 coreutils
make
printf 'Merhaba\n' | ./build/ipc-demo
```

Örnek çıktı her çalıştırmada farklı PID değerleri gösterir.

```text
Pipe | Ana süreç (PID 1332) -> İşçi A (PID 1333) | 7 bayt
Shared memory | İşçi A (PID 1333) -> İşçi B (PID 1334) | 7 bayt
Unix socket | İşçi B (PID 1334) -> Ana süreç (PID 1332) | ALINDI 7 bayt
EOF | İki işçi kapandı, semaforlar ve paylaşılan bellek temizlendi.
```

Etkileşimli denemek için `./build/ipc-demo` çalıştırın. Her mesajdan sonra Enter’a, bitirmek için boş satırın başında Ctrl+D’ye basın. Ana süreç pipe’ı kapatır. İşçi A paylaşılan belleğe kapanış işareti yazar. İşçi B soketi kapatır. Ana süreç iki işçinin çıkış durumunu kontrol eder ve ortak kaynakları temizler.

## Mesaj biçimi ve sınırlar

Üç kanal da uzunluğu ağ bayt sırasında 4 baytlık başlıkla taşır. En fazla 996 veri baytıyla birlikte çerçeve 1.000 bayta ulaşır. Satır sonu (LF veya CRLF) uzunluğa dahil edilmez. UTF-8’de `ş` iki bayttır. Boş ve fazla uzun satırlar pipe’a yazılmadan reddedilir. Sonraki satır işlenmeye devam eder.

Ana süreç bir yanıt almadan sonraki isteği göndermez. Sokette okuma için 3 saniyelik zaman aşımı vardır. Bir işçi erken çıkarsa veya yanıt gelmezse ana süreç kalan işçileri sonlandırır, kaynakları temizler ve hata kodu döndürür.

## Testler

```sh
make test
```

Bu komut bağımsız modül testlerini, Talha’nın uçtan uca testini ve satır işleme testlerini çalıştırır. Yalnızca birleşik akışı denemek için `bash tests/test_ipc_integration.sh` çalıştırın. Aşağıdaki örnekte 996 bayt kabul edilir, 997 bayt reddedilir ve `son` için 3 baytlık alındı yanıtı gelir.

```sh
python3 -c 'print("a"*996); print("a"*997); print("son")' | ./build/ipc-demo
```

Bağımsız denemeler için `make pipe-demo && ./build/pipe-demo`, `make test-shm` veya `make test-socket` kullanın. `make clean` derlenen programları kaldırır.

Proje dokümanı ve akış şeması [OS Trello panosunda](https://trello.com/b/jKmoDGeo/os) yer alır.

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
