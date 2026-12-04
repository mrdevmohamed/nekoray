#include "payload_editor.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QTextCursor>

namespace {

// Mirrors expandPayload in go/cmd/wasla_core/sshx/payload.go.
// Keep in sync with the engine; the core stays authoritative.
const QList<PayloadPlaceholder> kPlaceholders = {
    {QStringLiteral("[crlf]"), QStringLiteral("new line (CRLF)")},
    {QStringLiteral("[host]"), QStringLiteral("SSH server host")},
    {QStringLiteral("[host_port]"), QStringLiteral("SSH server host:port")},
    {QStringLiteral("[lf]"), QStringLiteral("new line (LF)")},
    {QStringLiteral("[method]"), QStringLiteral("CONNECT")},
    {QStringLiteral("[netData]"), QStringLiteral("CONNECT host:port HTTP/1.0")},
    {QStringLiteral("[port]"), QStringLiteral("SSH server port")},
    {QStringLiteral("[protocol]"), QStringLiteral("HTTP/1.1")},
    {QStringLiteral("[random]"), QStringLiteral("fresh nonce per connection")},
    {QStringLiteral("[raw]"), QStringLiteral("CONNECT host:port HTTP/1.0 + blank line")},
    {QStringLiteral("[realData]"), QStringLiteral("CONNECT host:port HTTP/1.0")},
    {QStringLiteral("[real_raw]"), QStringLiteral("CONNECT host:port HTTP/1.0 + blank line")},
    {QStringLiteral("[ssh]"), QStringLiteral("SSH server host:port")},
    {QStringLiteral("[ssh_host]"), QStringLiteral("SSH server host")},
    {QStringLiteral("[ssh_port]"), QStringLiteral("SSH server port")},
    {QStringLiteral("[ua]"), QStringLiteral("default User-Agent")},
};

// The engine's default User-Agent ([ua]), verbatim from
// payload.go. Display/preview only.
const char kDefaultUserAgent[] =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36";

// Fixed sample nonce for [random] in the preview. The core mints
// a fresh nonce per connection; the preview only shows the shape.
const char kSampleNonce[] = "0123456789abcdef";

} // namespace

const QList<PayloadPlaceholder> &PayloadPlaceholders::all() { return kPlaceholders; }

bool PayloadPlaceholders::isKnown(const QString &nameWithBrackets) {
    for (const auto &p: kPlaceholders) {
        if (p.name == nameWithBrackets) return true;
    }
    return false;
}

QString PayloadPlaceholders::defaultUserAgent() { return QString::fromLatin1(kDefaultUserAgent); }

QString PayloadPlaceholders::expand(const QString &tmplate, const QString &sshHost, int sshPort) {
    // net.JoinHostPort: an IPv6 host gets brackets.
    QString hostPort;
    if (sshHost.contains(':')) {
        hostPort = QStringLiteral("[") + sshHost + QStringLiteral("]:") + QString::number(sshPort);
    } else {
        hostPort = sshHost + QStringLiteral(":") + QString::number(sshPort);
    }
    const QString raw = QStringLiteral("CONNECT ") + hostPort + QStringLiteral(" HTTP/1.0\r\n\r\n");
    const QString netData = QStringLiteral("CONNECT ") + hostPort + QStringLiteral(" HTTP/1.0");
    // Same order as strings.NewReplacer in expandPayload: longer
    // names first, so [host_port] wins over [host].
    const QList<QPair<QString, QString>> replacements = {
        {QStringLiteral("[host_port]"), hostPort},
        {QStringLiteral("[ssh_host]"), sshHost},
        {QStringLiteral("[ssh_port]"), QString::number(sshPort)},
        {QStringLiteral("[real_raw]"), raw},
        {QStringLiteral("[realData]"), netData},
        {QStringLiteral("[netData]"), netData},
        {QStringLiteral("[protocol]"), QStringLiteral("HTTP/1.1")},
        {QStringLiteral("[host]"), sshHost},
        {QStringLiteral("[port]"), QString::number(sshPort)},
        {QStringLiteral("[ssh]"), hostPort},
        {QStringLiteral("[method]"), QStringLiteral("CONNECT")},
        {QStringLiteral("[random]"), QString::fromLatin1(kSampleNonce)},
        {QStringLiteral("[crlf]"), QStringLiteral("\r\n")},
        {QStringLiteral("[lf]"), QStringLiteral("\n")},
        {QStringLiteral("[raw]"), raw},
        {QStringLiteral("[ua]"), QString::fromLatin1(kDefaultUserAgent)},
    };
    // Single pass: replacement values are never re-scanned, and
    // unknown [placeholders] are copied through untouched.
    QString out;
    out.reserve(tmplate.size());
    int i = 0;
    while (i < tmplate.size()) {
        bool matched = false;
        if (tmplate.at(i) == '[') {
            for (const auto &pair: replacements) {
                if (tmplate.mid(i, pair.first.size()) == pair.first) {
                    out += pair.second;
                    i += pair.first.size();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            out += tmplate.at(i);
            ++i;
        }
    }
    return out;
}

PayloadHighlighter::PayloadHighlighter(QTextDocument *doc) : QSyntaxHighlighter(doc) {}

void PayloadHighlighter::highlightBlock(const QString &text) {
    static const QRegularExpression re(QStringLiteral("\\[([A-Za-z_]+)\\]"));
    QTextCharFormat knownFormat;
    QColor link = QApplication::palette().link().color();
    if (!link.isValid()) link = QColor(0x2a7fff);
    knownFormat.setForeground(link);
    knownFormat.setFontWeight(QFont::Bold);
    QTextCharFormat unknownFormat;
    unknownFormat.setForeground(QColor(0xe74c3c));
    unknownFormat.setFontWeight(QFont::Bold);
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        auto match = it.next();
        setFormat(match.capturedStart(), match.capturedLength(),
                  PayloadPlaceholders::isKnown(match.captured(0)) ? knownFormat : unknownFormat);
    }
}

PayloadEditor::PayloadEditor(QWidget *parent) : QPlainTextEdit(parent) {
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    highlighter = new PayloadHighlighter(document());

    // Parented to the editor so it is destroyed with it; the
    // Qt::Popup flag still makes it a top-level popup window.
    completer = new QListWidget(this);
    completer->setWindowFlags(Qt::Popup);
    completer->setFocusPolicy(Qt::NoFocus);
    completer->setSelectionMode(QAbstractItemView::SingleSelection);
    completer->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    completer->setFont(font());
    completer->hide();
    completer->installEventFilter(this);
    connect(completer, &QListWidget::itemClicked, this, [=](QListWidgetItem *item) {
        insertCompletion(item->data(Qt::UserRole).toString());
    });
    connect(this, &QPlainTextEdit::textChanged, this, &PayloadEditor::updateCompletion);
}

void PayloadEditor::keyPressEvent(QKeyEvent *e) {
    if (completer->isVisible()) {
        int row = completer->currentRow();
        int count = completer->count();
        if (e->key() == Qt::Key_Down) {
            completer->setCurrentRow(qMin(row + 1, count - 1));
            return;
        }
        if (e->key() == Qt::Key_Up) {
            completer->setCurrentRow(qMax(row - 1, 0));
            return;
        }
        if (e->key() == Qt::Key_Escape) {
            hideCompletion();
            return;
        }
        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Tab) {
            if (auto *item = completer->currentItem()) {
                insertCompletion(item->data(Qt::UserRole).toString());
            } else {
                hideCompletion();
            }
            return;
        }
        if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right || e->key() == Qt::Key_Home ||
            e->key() == Qt::Key_End || e->key() == Qt::Key_PageUp || e->key() == Qt::Key_PageDown) {
            hideCompletion();
        }
        // Any other key falls through: typing a letter refreshes
        // the filter via textChanged; other keys hide via the
        // focus/text change paths.
    }
    QPlainTextEdit::keyPressEvent(e);
}

// The popup is a top-level window, so while it is open it holds the
// keyboard grab and key presses arrive here, not at the editor.
// Forward typing (and cursor keys) to the editor so the text and
// the filter keep updating; navigation inside the list is left to
// the list itself, and Enter/Tab/Esc are handled here.
bool PayloadEditor::eventFilter(QObject *watched, QEvent *event) {
    if (watched == completer && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        switch (keyEvent->key()) {
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
            return false; // list moves its own selection
        case Qt::Key_Escape:
            hideCompletion();
            return true;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Tab:
            if (auto *item = completer->currentItem()) {
                insertCompletion(item->data(Qt::UserRole).toString());
            } else {
                hideCompletion();
            }
            return true;
        default:
            QApplication::sendEvent(this, keyEvent);
            return true;
        }
    }
    return QPlainTextEdit::eventFilter(watched, event);
}

void PayloadEditor::focusOutEvent(QFocusEvent *e) {
    // Showing the popup makes the editor lose window activation,
    // which arrives here as a focus-out. Do not hide the popup we
    // just opened because of it; Qt::Popup closes it on an outside
    // click, and the other hide paths (Esc, Enter, no match) cover
    // the rest.
    if (!completer->isVisible()) {
        hideCompletion();
    }
    QPlainTextEdit::focusOutEvent(e);
}

void PayloadEditor::updateCompletion() {
    if (isReadOnly()) {
        hideCompletion();
        return;
    }
    const QString before = toPlainText().left(textCursor().position());
    static const QRegularExpression re(QStringLiteral("\\[([A-Za-z_]*)$"));
    auto match = re.match(before);
    if (!match.hasMatch()) {
        hideCompletion();
        return;
    }
    showCompletion(match.captured(1));
}

void PayloadEditor::showCompletion(const QString &prefix) {
    completer->clear();
    for (const auto &p: PayloadPlaceholders::all()) {
        const QString bare = p.name.mid(1, p.name.size() - 2);
        if (bare.startsWith(prefix, Qt::CaseInsensitive)) {
            auto *item = new QListWidgetItem(p.name + QStringLiteral("  —  ") + p.meaning);
            item->setData(Qt::UserRole, p.name);
            completer->addItem(item);
        }
    }
    if (completer->count() == 0) {
        hideCompletion();
        return;
    }
    completer->setCurrentRow(0);
    const int rowHeight = completer->sizeHintForRow(0);
    const int rows = qMin(completer->count(), 8);
    completer->setFixedWidth(completer->sizeHintForColumn(0) + 24);
    completer->setFixedHeight(rows * rowHeight + 4);
    const QPoint pos = mapToGlobal(cursorRect().bottomLeft());
    completer->move(pos);
    completer->show();
}

void PayloadEditor::hideCompletion() {
    completer->hide();
}

void PayloadEditor::insertCompletion(const QString &placeholder) {
    const QString before = toPlainText().left(textCursor().position());
    static const QRegularExpression re(QStringLiteral("\\[([A-Za-z_]*)$"));
    auto match = re.match(before);
    if (!match.hasMatch()) {
        hideCompletion();
        return;
    }
    QTextCursor cursor = textCursor();
    const int end = cursor.position();
    cursor.setPosition(end - match.capturedLength(0));
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.insertText(placeholder);
    setTextCursor(cursor);
    hideCompletion();
}
