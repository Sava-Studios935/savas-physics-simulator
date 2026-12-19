# Digitalni potpis (code signing) — šta je i kako se radi

Instaler i program trenutno NISU potpisani. Windows SmartScreen i neki antivirusi zato mogu da prikažu upozorenje
("nepoznat izdavač") za svaki nov, nepotpisan program — to nije virus, nego nedostatak potpisa i reputacije.

Pravi potpis (Authenticode) može da izda samo sertifikaciona kuća (CA) posle provere identiteta. Ne može se "napraviti"
lokalno: samopotpisani sertifikat ne uklanja upozorenja (samo ti lično veruješ sebi).

Opcije (od najjeftinije):
* **Azure Trusted Signing** (Microsoft, oko 10 USD/mes.) — provera identiteta firme/osobe, kratkoročni sertifikati.
* **OV code-signing sertifikat** (Certum, Sectigo, DigiCert… oko 60–400 USD/god.) — dolazi na USB tokenu ili u cloud-u.
* **EV sertifikat** (skuplji) — odmah gradi SmartScreen reputaciju.
* **SignPath Foundation** — besplatno za open-source projekte.

Posle nabavke sertifikata (.pfx fajl):

    sudo apt install osslsigncode makensis
    tools/sign.sh putanja/do/sertifikat.pfx 'lozinka'

Skripta potpisuje .exe, ponovo pravi instaler (sa potpisanim .exe unutra) i potpisuje i instaler (SHA-256 + vremenski žig).
Na Windowsu isto radi `signtool sign /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 /a SavasPhysicsSimulator-Setup.exe`.

Dok nema potpisa: pošalji exe/instaler na https://www.microsoft.com/wdsi/filesubmission (Microsoft Defender) kao "false positive",
isto i drugim proizvođačima antivirusa — to smanjuje lažne alarme.
Program je već pravljen da bude što manje sumnjiv: bez admin prava (instalacija u korisnički profil), bez pakera (UPX),
statički linkovan, sa verzijom i opisom u svojstvima fajla, bez mrežnog koda.
