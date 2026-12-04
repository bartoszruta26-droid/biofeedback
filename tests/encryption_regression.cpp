#include "data/Encryption.hpp"
#include <iostream>
int main() {
    const std::string key = Encryption::generateKey();
    const std::string plain = "biofeedback-patient-record";
    const std::string cipher = Encryption::encrypt(plain, key);
    if (cipher.rfind("BFENC:v1:", 0) != 0) return 1;
    if (Encryption::decrypt(cipher, key) != plain) return 2;
    int errors = 0;
    bool genericOnly = true;
    Encryption::setConsoleOutputEnabled(false);
    Encryption::setMinimumLogLevel(EncryptionTypes::EncryptionLogLevel::ERROR);
    Encryption::setErrorCallback([&](const std::string& message) {
        ++errors;
        genericOnly = genericOnly && (message == "Decryption failed" || message == "Encryption failed");
        (void)Encryption::isConsoleOutputEnabled();
    });
    bool wrongKey = false;
    try { (void)Encryption::decrypt(cipher, std::string(32, 'x')); } catch (...) { wrongKey = true; }
    if (!wrongKey) return 3;
    std::string tampered = cipher;
    const auto pos = tampered.size() - 2;
    tampered[pos] = tampered[pos] == 'A' ? 'B' : 'A';
    bool badTag = false;
    try { (void)Encryption::decrypt(tampered, key); } catch (...) { badTag = true; }
    if (!badTag) return 4;
    bool legacyRejected = false;
    try { (void)Encryption::decrypt("YWJj", key); } catch (...) { legacyRejected = true; }
    if (!legacyRejected) return 5;
    bool rejected = false;
    try { (void)Encryption::encrypt(plain,"short"); } catch (...) { rejected = true; }
    Encryption::setErrorCallback({});
    if (!rejected || errors != 4 || !genericOnly) return 6;
    std::cout << "OK: encryption_regression\n";
    return 0;
}
