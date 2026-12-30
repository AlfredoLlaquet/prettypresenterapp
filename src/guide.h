#pragma once

#include <QDesktopServices>
#include <QFile>
#include <QImage>
#include <QHash>
#include <QKeySequence>
#include <QRegularExpression>
#include <QScrollBar>
#include <QShortcut>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>

// The installer and the Help window use the same illustrated README as GitHub.
class PresenterGuide final : public QTextBrowser {
    QHash<QString, int> sections;

    void follow(const QUrl &link)
    {
        if (link.scheme() == "https") {
            QDesktopServices::openUrl(link);
            return;
        }
        if (sections.contains(link.fragment())) {
            QTextCursor cursor(document());
            cursor.setPosition(sections.value(link.fragment()));
            setTextCursor(cursor);
            verticalScrollBar()->setValue(verticalScrollBar()->value() + cursorRect().top() - 12);
            return;
        }
        if (link.path().endsWith(".png") || link.path().endsWith("LICENSE")) {
            const QUrl repository("https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/");
            QString path = link.path();
            if (path.startsWith("/guide/")) path.remove(0, 7);
            QDesktopServices::openUrl(repository.resolved(QUrl(path)));
        }
    }

public:
    PresenterGuide()
    {
        setWindowTitle("Pretty Presenter™ Help");
        resize(900, 720);
        document()->setDocumentMargin(18);
        document()->setBaseUrl(QUrl("qrc:/guide/"));
        setOpenLinks(false);
        connect(this, &QTextBrowser::anchorClicked, this, &PresenterGuide::follow);
        auto *closeKey = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        connect(closeKey, &QShortcut::activated, this, &QWidget::close);
        QFile source(":/guide/README.md");
        if (!source.open(QIODevice::ReadOnly)) return;
        QString guide = QString::fromUtf8(source.readAll());
        // GitHub uses HTML for the two decorations beside the introductory text.
        guide.replace(QRegularExpression("^# <a .*?</a> "), "# ");
        guide.replace(QRegularExpression("<table>.*?</a></td><td>(.*?)</td></tr></table>"), "\\1");
        setMarkdown(guide);
        const QRegularExpression punctuation("[^a-z0-9 -]");
        for (auto block = document()->begin(); block.isValid(); block = block.next()) {
            if (block.blockFormat().headingLevel() == 0) continue;
            const QString anchor = block.text().toLower().remove(punctuation).replace(' ', '-');
            sections.insert(anchor, block.position());
        }
    }

    bool ready() const
    {
        return sections.contains("cloud-storage") && sections.contains("install") && sections.contains("nerd-section") &&
               sections.contains("listening-history") && sections.contains("music-encyclopedia") &&
               !QImage(":/guide/docs/details.png").isNull() && !QImage(":/guide/docs/detailed-banner.png").isNull();
    }
};
