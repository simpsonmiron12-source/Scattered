# OCR Audio licensing

**One free lifetime license per person, for every OCR Audio plugin, on one computer. It's all run by your Base44 site.**

```
 Your Base44 site                                   Any OCR Audio plugin
 ────────────────                                   ────────────────────
 FREE DOWNLOAD ─► getFreeLicense                    30-day full trial, then SILENT
                  makes OCRA-XXXX-XXXX-XXXX
                  (one per email) + emails it
                                                    customer pastes key ─► Activate
                  activateLicense ◄──────────────── key + this computer's ID
                  1st computer: locks it, returns
                  a token signed with YOUR key ───► saved for ALL OCR plugins on this computer,
                  any other computer: refused        checked offline from then on
```

| Situation | What happens |
|---|---|
| Fresh install | 30 days, everything unlocked |
| Day 31, no license | Output fades to silence; a panel asks for the license |
| License entered | One online check, then unlocked forever, offline |
| Another OCR Audio plugin on the same computer | Already unlocked, no second activation |
| Same license on another computer | Refused: "already activated on another computer" |
| License file copied to another computer | Ignored, because the token names the computer it was made for |
| Someone makes their own keys | Useless: plugins accept only tokens signed by your private key |
| Customer gets a new computer | You clear `machine_id` in Base44 → Data → OcrLicense |

**Setup:** `Scattered-Builder.bat` → **LICENSE SETUP** does everything: key, Base44 kit and prompt, the plugin config file, and live tests. Step by step: [website/README-BASE44.md](website/README-BASE44.md).

**A new plugin:** copy `Source/ocr_licensing/` (with your header), then:
```cpp
ocr::LicenseConfig cfg;  cfg.productId = "reverbman";  cfg.productName = "ReverbMan";
ocr::LicenseClient license { cfg };
// processBlock:  if (license.shouldSilence()) buffer.clear();
```
Nothing changes on the website.

**Technical:**
- Token = `base64url(payload) . base64url(RSA-2048 PKCS#1 v1.5 SHA-256 signature)`.
- Payload = `{v:2, product:"*", key, machine, email, name, issued}`.
- Machine ID = salted SHA-256 of JUCE's `getUniqueDeviceID()`, the same for every OCR plugin on that computer.
- The license is stored at `<AppData>/OCR Audio/OCRAudio.license`.
- The trial clock is kept in two places per plugin.

**Limits:** no copy protection survives someone patching the plugin binary. This stops shared keys, copied license files and use past the trial without a license.
