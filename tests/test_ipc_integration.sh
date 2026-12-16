#!/usr/bin/env bash

# Komut hatalarını ve tanımsız değişkenleri kontrol et.
set -euo pipefail

# Betik nereden çalıştırılırsa çalıştırılsın
# proje ana klasörüne geç.
cd "$(dirname "${BASH_SOURCE[0]}")/.."

# Programın kapanması için maksimum bekleme süresi.
TIMEOUT_SECONDS=10

# Geçici test girdi ve çıktı dosyaları oluştur.
INPUT_FILE=$(mktemp)
OUTPUT_FILE=$(mktemp)

# Betik sona erdiğinde geçici dosyaları sil.
trap 'rm -f "$INPUT_FILE" "$OUTPUT_FILE"' EXIT

echo "=== IPC ENTEGRASYON TESTLERI ==="

# 1. Birleşik projeyi derle.
echo "[INFO] Proje derleniyor..."

make

# 2. Test girdilerini oluştur.
# Merhaba: 7 bayt
# 996 adet a: kabul edilmesi gereken maksimum boyut
# 997 adet a: reddedilmesi gereken boyut
# son: reddedilmeden sonra iletişimin devam ettiğini gösterir.

python3 - <<'PY' > "$INPUT_FILE"
print("Merhaba")
print("a" * 996)
print("a" * 997)
print("son")
PY

# 3. Test girdilerini stdin üzerinden programa gönder.
# Program 10 saniye içinde kapanmazsa timeout hata verir.
# stdout ve stderr aynı çıktı dosyasına kaydedilir.
echo "[INFO] Birlesik demo calistiriliyor..."

if timeout -k 2s "${TIMEOUT_SECONDS}s" \
    stdbuf -oL -eL ./build/ipc-demo \
    < "$INPUT_FILE" > "$OUTPUT_FILE" 2>&1
then
    echo "[PASS] Program basariyla kapandi."
else
    STATUS=$?

    cat "$OUTPUT_FILE"

    if [[ "$STATUS" -eq 124 || "$STATUS" -eq 137 ]]; then
        echo "[FAIL] Program sure sinirinda kapanmadi."
    else
        echo "[FAIL] Program hata ile sonlandi: $STATUS"
    fi

    exit 1
fi

# 4. Programın gerçek terminal çıktısını göster.
echo
echo "=== PROGRAM CIKTISI ==="

cat "$OUTPUT_FILE"

echo
echo "=== TEST SONUCLARI ==="

# Ret mesajının hangi ifadelerle gösterilebileceğini tanımla.
# Birleşik programın gerçek çıktı formatına göre değiştirilebilir.
REJECT_REGEX="${IPC_REJECT_REGEX:-reddedildi|ret edildi|kabul edilmedi|too long}"

# 5. Çıktıdaki yanıtları ve ret mesajını sırasıyla çıkar.
ACTUAL=$(awk -v reject="$REJECT_REGEX" '
{
    if (match($0, /ALINDI[[:space:]]+[0-9]+[[:space:]]+bayt/)) {
        response = substr($0, RSTART, RLENGTH)
        split(response, parts, /[[:space:]]+/)
        print "ALINDI " parts[2]
    }
    else if (tolower($0) ~ reject) {
        print "RET"
    }
}
' "$OUTPUT_FILE")

# Beklenen cevap sırası.
EXPECTED=$'ALINDI 7\nALINDI 996\nRET\nALINDI 3'

# 6. Gerçek sonuçları beklenen sonuçlarla karşılaştır.
if [[ "$ACTUAL" != "$EXPECTED" ]]; then
    echo "[FAIL] Beklenen mesaj akisi dogrulanamadi."

    echo
    echo "Beklenen:"
    printf '%s\n' "$EXPECTED"

    echo
    echo "Gerceklesen:"
    printf '%s\n' "$ACTUAL"

    exit 1
fi

echo "[PASS] Merhaba: 7 bayt"
echo "[PASS] 996 bayt kabul edildi."
echo "[PASS] 997 bayt reddedildi."
echo "[PASS] Ret sonrasinda 3 baytlik mesaj kabul edildi."
echo "[PASS] EOF ve program kapanisi dogrulandi."
echo "[PASS] Yanit sirasi dogru."

echo
echo "TUM ENTEGRASYON TESTLERI BASARILI"

exit 0