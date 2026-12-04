#pragma once

#include <QListWidget>
#include <QPlainTextEdit>
#include <QSyntaxHighlighter>

// Payload placeholders for the SSH custom-payload template engine.
//
// The engine lives in go/cmd/wasla_core/sshx/payload.go
// (expandPayload). The core stays authoritative; this table is
// display-only (autocomplete + highlighting + live preview) and
// must mirror the engine exactly:
//   - all substitutions resolve against the REAL sshd address
//     (resolveSSHHost/resolveSSHPort), not the front proxy.
//   - unknown [placeholders] are left untouched by the engine.
//   - [random] gets a fresh nonce per connection; the preview
//     below shows a fixed sample nonce instead.
struct PayloadPlaceholder {
    QString name;    // with brackets, e.g. "[host]"
    QString meaning; // short description shown in the popup
};

class PayloadPlaceholders {
public:
    // All 16 spellings the engine supports, alphabetical.
    static const QList<PayloadPlaceholder> &all();

    static bool isKnown(const QString &nameWithBrackets);

    static QString defaultUserAgent();

    // Single-pass expansion mirroring strings.NewReplacer in
    // expandPayload: longer names first, replacement values are
    // never re-scanned, unknown placeholders left untouched.
    static QString expand(const QString &tmplate, const QString &sshHost, int sshPort);
};

class PayloadHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit PayloadHighlighter(QTextDocument *doc);

protected:
    void highlightBlock(const QString &text) override;
};

// QPlainTextEdit for the payload template with:
//   - monospace font and [placeholder] highlighting (known ones
//     in the link color, unknown ones in red — a typo like [hots]
//     should stand out),
//   - autocomplete: typing "[" opens a filtered popup listing the
//     matching placeholders with their meaning; Up/Down navigates,
//     Enter/Tab inserts, Esc closes, click inserts.
// No insert-chips row: Jana explicitly rejected it (2026-12-04);
// autocomplete is the only insertion aid.
class PayloadEditor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit PayloadEditor(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void updateCompletion();

private:
    void showCompletion(const QString &prefix);
    void hideCompletion();
    void insertCompletion(const QString &placeholder);

    QListWidget *completer = nullptr;
    PayloadHighlighter *highlighter = nullptr;
};
