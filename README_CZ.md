# Amazon S3 Plugin pro Open Salamander (x64)

Samostatný souborový plugin (FS) pro [Open Salamander 5.0](https://github.com/OpenSalamander/salamander) (x64) umožňující přímou práci s **Amazon S3** a S3-kompatibilními cloudovými úložišti.

> Copyright © 2026 fila-73  
> Vychází ze šablony SDK Open Salamander.

**Aktuální verze: 1.1** (tag vydání `v1.1`; verze souboru `s3.spl` / `.slg` je `1.1 (x64)`). První veřejné vydání `v0.1.0` mělo už verzi souboru `1.0`, proto toto vydání pokračuje verzí 1.1, aby bylo v katalogu aktualizací novější.

---

## Klíčové vlastnosti

- **Široká kompatibilita s cloudovými úložišti**:
  - **AWS S3** (všechny standardní AWS regiony)
  - **MinIO** (on-premise / privátní instalace)
  - **Cloudflare R2**
  - **Wasabi Hot Cloud Storage**
  - **Backblaze B2** (S3 kompatibilní rozhraní)
  - **Ceph / LocalStack / DigitalOcean Spaces / Linode Object Storage**

- **Autentizace a bezpečnost**:
  - Kompletní implementace podepisování požadavků **AWS Signature Version 4 (SigV4)**.
  - Využití nativního Windows Cryptography Next Generation (**`bcrypt.dll`**) pro hardwarově akcelerované SHA-256 a HMAC-SHA256 výpočty bez nutnosti externích knihoven.
  - Dočasné přihlašovací údaje: pole **Token relace (STS)** v dialogu Připojení (načítá se i z `aws_session_token` v profilech AWS), posílá se jako `x-amz-security-token`.
  - Automatická detekce a načítání existujících profilů z **`~/.aws/credentials`** a **`~/.aws/config`** (např. `[default]`, `[prod]`, `[stage]`).
  - Možnost manuální konfigurace Access Key ID, Secret Access Key, vlastního regionu a Endpoint URL.
  - Uložené relace v konfiguraci Open Salamanderu (registr nebo konfigurační soubor); tajný přístupový klíč a token relace jsou šifrované pomocí Windows DPAPI (aktuální uživatel Windows, tento počítač).

- **Souborové operace a správa objektů**:
  - Výpis všech dostupných bucketů na kořenové úrovni (`s3:/`).
  - Navigace ve virtuálních složkách uvnitř bucketů.
  - Kopírování (F5) mezi S3 a diskem oběma směry s oknem průběhu (jednorázové nahrání do 5 GiB; přerušený přenos se nenavazuje).
  - Prohlížení souborů (F3): objekt se stáhne do cache Salamanderu a otevře v prohlížeči.
  - Mazání souborů, složek i bucketů (F8).
  - Vytváření bucketů a složek (F7).
  - Přejmenování objektů a složek (Shift+F6) přes S3 `CopyObject` + `DeleteObject`, s ověřením před smazáním originálu.
  - Výpočet velikosti složek (nabídka pluginu).
  - Nepodporuje se: přesun (F6), přímá úprava vzdálených souborů (F4), dialog vlastností, změna atributů, kopírování z S3 na S3.

- **Moderní architektura a vzhled**:
  - Nativní a rychlá síťová vrstva přes **WinHTTP** (`winhttp.dll`) s podporou TLS 1.2/1.3 a systémových proxy.
  - Plná integrace tmavého režimu (Dark Mode) sjednoceného se stylem Open Salamandera.
  - Jazyková lokalizace (`Czech.slg` a `English.slg`).

---

## Struktura projektu

| Soubor / Adresář | Popis |
|------------------|-------|
| `src/s3sigv4.h/.cpp` | Generátor SigV4 podpisů (Canonical Request, String to Sign, HMAC SHA-256). |
| `src/awscred.h/.cpp` | Parser konfiguračních souborů `~/.aws/credentials` a `~/.aws/config`. |
| `src/s3conn.h/.cpp` | REST API komunikace přes WinHTTP (ListBuckets, ListObjectsV2 s pokračovacími tokeny, GetObject, PutObject, DeleteObject, HeadObject). |
| `src/s3glue.h/.cpp` | Lepidlo propojující rozhraní Salamandera s `CS3Connection`. |
| `src/fs1.cpp` | Přihlašovací dialog (`ConnectDlgProc`), správa profilů a zadávání klíčů. |
| `src/fs2.cpp` | Implementace souborových operací (ChangePath, ListCurrentPath, Copy, Delete, CreateDir, QuickRename, Properties). |
| `src/menu.cpp` | Obsluha položek menu (Spočítat velikost složky, Odpojit, Nápověda). |
| `src/help.h/.cpp` | Otevírá vlastní CHM pluginu (jazyk podle načteného `.slg`, náhradně angličtina). |
| `src/lang/` | České a anglické textové zdroje a dialogové šablony pro `.slg`. |
| `test/test_sigv4.cpp` | Jednotkové testy pro SigV4 podpis a parsování AWS profilů. |

---

## Sestavení

Vyžaduje Visual Studio (MSVC, x64) a plugin SDK Open Salamanderu (`plugins\shared`). SDK se hledá v `..\..\samandarin\src` vzhledem k tomuto repozitáři; lze přepsat pomocí `/p:SalamanderSdkDir=<cesta do adresáře obsahujícího plugins\shared>`.

```powershell
MSBuild src\vcxproj\s3.vcxproj /p:Configuration=Release /p:Platform=x64
```

Výstup je v `build\Release_x64\`: `s3.spl`, `lang\english.slg` a `lang\czech.slg`.

Verze se nastavuje v `src/versinfo.rh2` (`VERSINFO_MAJOR`, `VERSINFO_MINORA`, `VERSINFO_MINORB`) a musí odpovídat tagu vydání (tag `v1.1` = `1 / 1 / 0`, verze souboru `1.1 (x64)`), protože updater porovnává verzi souboru `s3.spl` se svým katalogem (přípona platformy se ignoruje).

### Nápověda

Plugin má vlastní nápovědu HTML Help (CHM) v angličtině a češtině: uživatelskou příručku, podrobný postup získání přístupových údajů AWS (uživatel IAM, přístupový klíč, minimální politika S3), poznámky ke službám kompatibilním s S3 (MinIO, Backblaze B2, Wasabi, ...) a řešení potíží. Otevře se tlačítkem **Nápověda** / klávesou **F1** v dialogu Připojení a položkou **Nápověda (S3)** v nabídce pluginu.

**Sestavení nápovědy.** Vyžaduje HTML Help Workshop (`hhc.exe`; hledá se v `%LOCALAPPDATA%\Programs\HTML Help Workshop` nebo `Program Files (x86)`, případně nastavte proměnnou prostředí `HHC`). Zdroje jsou v `src\help\english` a `src\help\czech` (stránky v UTF-8; české `.hhp/.hhc/.hhk` jsou záměrně ve Windows-1250, jak vyžaduje kompilátor). Spusťte:

```powershell
src\help\compile.bat
```

Výstup: `build\Release_x64\help\english\s3.chm` a `build\Release_x64\help\czech\s3.chm`, tedy v `help\<jazyk>\` vedle `s3.spl`. Soubory `.chm` se do repozitáře neukládají.

**Jak se nápověda hledá.** Plugin otevírá svůj CHM sám (ne přes hledání nápovědy Salamanderu). Jazyk je jazyk načteného jazykového modulu pluginu: s `czech.slg` se otevře česká nápověda, s jiným jazykem anglická. Vyhrává první existující soubor:

1. `<složka pluginu>\help\<jazyk>\s3.chm`
2. `<složka pluginu>\help\english\s3.chm`
3. `<složka Salamanderu>\help\<jazyk>\s3.chm`, potom `<složka Salamanderu>\help\english\s3.chm`

Pokud žádný neexistuje, okno se zprávou ukáže složku, kde se nápověda očekává (1).

**Rozložení zipu vydání** (obsah `build\Release_x64`, rozbalený do `plugins\s3\`):

```
plugins\s3\s3.spl
plugins\s3\lang\english.slg
plugins\s3\lang\czech.slg
plugins\s3\help\english\s3.chm
plugins\s3\help\czech\s3.chm
```

---

## Licence
Postaveno na Open Salamander SDK (SPDX / GPL-2.0-or-later). Vlastní komponenty Copyright © 2026 fila-73.
