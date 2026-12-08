// End-to-end licensing test: the real Base44 function files (run by a small mock Base44 runtime)
// + the real OCRLicensing module. Usage: licensing_e2e <base-url> <modulusHex> <exponentHex> <license-key>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "ocr_licensing/OCRLicensing.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c, msg) do { bool ok_ = (c); std::printf ("%s  %s\n", ok_ ? "PASS" : "FAIL", juce::String (msg).toRawUTF8()); if (! ok_) ++fails; } while (0)
using State = ocr::LicenseClient::State;

static ocr::HttpResult curlPost (const juce::String& url, const juce::String& json)
{
    auto f = juce::File::createTempFile (".json"); f.replaceWithText (json);
    juce::ChildProcess cp;
    cp.start (juce::StringArray { "curl", "-s", "-w", "\n%{http_code}", "-X", "POST", "-H", "Content-Type: application/json",
                                  "--data-binary", "@" + f.getFullPathName(), url });
    auto out = cp.readAllProcessOutput(); f.deleteFile();
    ocr::HttpResult r;
    r.status = out.fromLastOccurrenceOf ("\n", false, false).trim().getIntValue();
    r.body = out.upToLastOccurrenceOf ("\n", false, false);
    return r;
}

int main (int, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String base = argv[1], n = argv[2], e = argv[3], licKey = argv[4];
    auto dir = juce::File ("/tmp/lictest/state"); dir.deleteRecursively();

    auto cfgFor = [&] (juce::String product, juce::String name) {
        ocr::LicenseConfig c; c.productId = product; c.productName = name;
        c.activateUrl = base + "/functions/activateLicense"; c.modulusHex = n; c.exponentHex = e;
        c.folder = dir.getChildFile (name); c.backupFolder = dir.getChildFile ("bk");
        c.sharedFolder = dir.getChildFile ("shared"); c.useBuiltInServerConfig = false; return c; };

    {
        ocr::LicenseClient lc (cfgFor ("scattered", "Scattered"));
        CHECK (lc.getState() == State::Trial && lc.trialDaysLeft() == 30, "fresh install: 30-day trial");
        const auto now = juce::Time::currentTimeMillis();
        lc.setClockForTesting ([now] { return now + 31LL * 86400000LL; });
        CHECK (lc.shouldSilence(), "day 31 with no license: silent");
        lc.setTransport (curlPost);

        CHECK (lc.activate ("OCR-AAAAA-AAAAA-AAAAA-AAAAA").error == "bad_key", "old key format rejected");
        auto r = lc.activate ("OCRA-ZZZZ-ZZZZ-ZZZZ");
        CHECK (! r.ok && r.error == "invalid_key", "made-up key rejected by the website: " + r.message);
        r = lc.activate (" " + licKey.toLowerCase() + " ");
        CHECK (r.ok && lc.getState() == State::Licensed && ! lc.shouldSilence(), "website key activates (spaces/lower-case OK): " + r.message);
        CHECK (lc.getLicensedTo() == "Test Person", "licensed to the person who downloaded");
        CHECK (lc.activate (licKey).ok, "same computer can activate again");
    }
    {
        ocr::LicenseClient other (cfgFor ("reverbman", "ReverbMan"));     // a future plugin, never activated itself
        CHECK (other.getState() == State::Licensed, "a DIFFERENT OCR Audio plugin on this computer is unlocked by the same license");
    }
    {
        auto r = curlPost (base + "/functions/activateLicense",
                           "{\"license_key\":\"" + licKey + "\",\"product\":\"scattered\",\"machine_id\":\"" + juce::String::repeatedString ("ef", 32) + "\"}");
        CHECK (r.status == 409 && r.body.contains ("already_used"), "same key on another computer: refused (409)");
    }
    {   // signed by someone else's key -> rejected
        auto f = dir.getChildFile ("shared").getChildFile ("OCRAudio.license");
        auto xml = juce::parseXML (f); const auto tok = xml->getStringAttribute ("token");
        auto lc = std::make_unique<ocr::LicenseClient> (cfgFor ("scattered", "Scattered"));
        auto forged = juce::Base64::toBase64 ("{\"product\":\"*\",\"machine\":\"" + ocr::LicenseClient::machineId() + "\"}")
                          .replace ("+", "-").replace ("/", "_").trimCharactersAtEnd ("=") + "." + tok.fromFirstOccurrenceOf (".", false, false);
        xml->setAttribute ("token", forged); xml->writeTo (f); lc->refresh();
        CHECK (lc->getState() != State::Licensed, "forged license file rejected");
        xml->setAttribute ("token", tok); xml->writeTo (f); lc->refresh();
        CHECK (lc->getState() == State::Licensed, "genuine license file accepted (offline)");
        auto other = cfgFor ("scattered", "Scattered"); other.modulusHex = "c0ffee" + n.substring (6);
        ocr::LicenseClient wrongKey (other);
        CHECK (wrongKey.getState() != State::Licensed, "a plugin built with a different public key won't accept it");
    }
    {   // admin moves the license (clear machine_id) -> the other computer can now activate
        curlPost (base + "/_reset", "{\"key\":\"" + licKey + "\"}");
        auto r = curlPost (base + "/functions/activateLicense",
                           "{\"license_key\":\"" + licKey + "\",\"product\":\"scattered\",\"machine_id\":\"" + juce::String::repeatedString ("ef", 32) + "\"}");
        CHECK (r.status == 200, "after admin clears machine_id, a new computer can activate");
        curlPost (base + "/_revoke", "{\"key\":\"" + licKey + "\"}");
        ocr::LicenseClient lc (cfgFor ("scattered", "Scattered2"));
        lc.setTransport (curlPost);
        lc.removeFromThisComputer();
        CHECK (lc.activate (licKey).error == "revoked", "revoked key refused");
    }
    {   // offline
        ocr::LicenseClient lc (cfgFor ("scattered", "Scattered3"));
        lc.setTransport ([] (const juce::String&, const juce::String&) { return ocr::HttpResult {}; });
        CHECK (lc.activate (licKey).error == "offline", "no internet: friendly error, trial continues");
    }
    {
        auto c = cfgFor ("scattered", "Dev"); c.modulusHex = {};
        ocr::LicenseClient lc (c);
        CHECK (lc.getState() == State::DeveloperBuild && ! lc.shouldSilence(), "no keys built in: developer build");
    }
    std::printf ("\n%s (%d failures)\n", fails == 0 ? "ALL LICENSING TESTS PASSED" : "FAILURES", fails);
    return fails;
}
