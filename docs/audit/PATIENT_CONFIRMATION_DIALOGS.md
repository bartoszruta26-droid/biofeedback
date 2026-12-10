# MENU-021 — Explicit destructive confirmation in patient card

Baseline 7bcd5f7f6af762442518abe46bd2d78454d12fca. The bulk chart-removal API used a generic Yes/No question without an explicit safe default, and iterated a mutable table while publishing deletion signals. Single removal did not recheck edit mode or the selection after a modal dialog.

Changes: shared plain-text confirmation helper, default and Escape both No, explicit wording that these are repository deletion requests rather than display clearing. Guard nested deletion, capture stable identifiers, reject changed selection or changed bulk identity list, avoid reading mutable row positions while publishing deletion signals. No new bulk button or deletion capability added. Existing repository signal ownership and version policy retained. Actual widget test drives No, changed selection and explicit Yes with synthetic identifiers only, including bulk cancellation.

Limitations: repository persistence/deletion acknowledgment and transactional bulk removal remain separate work; UI row removal is not proof of durable deletion. No changes to measurement, calibration, clinical algorithms or games. Context7 reference https://doc.qt.io/qt-6/qmessagebox.html (Qt6 documentation served; Qt5-compatible APIs used). CI pending.
