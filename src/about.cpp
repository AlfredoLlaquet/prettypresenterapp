#include "about.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {
const auto credits = QStringLiteral("Created and directed by Alfredo Llaquet-Alsina. Implemented by ChatGPT.");
const auto project = QStringLiteral("https://github.com/AlfredoLlaquet/prettypresenterapp");
const auto badge = QStringLiteral("https://github.com/AlfredoLlaquet/bsd-first");
const auto principle = QStringLiteral("We build and test on BSD from the beginning. The same application runs on OpenBSD, FreeBSD, Linux, macOS and Windows.");

QString notice(const QString &name)
{
    QFile file(":/about/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QDialogButtonBox *closeButtons(QDialog *dialog)
{
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    return buttons;
}

void initialSize(QDialog *dialog, QSize size)
{
    const auto available = dialog->screen()->availableGeometry().size();
    dialog->resize(size.expandedTo(dialog->sizeHint()).boundedTo(available * 0.9));
}
}

Licenses::Licenses() : filter(new QLineEdit), topics(new QListWidget), reader(new QTextBrowser)
{
    setWindowTitle("Licenses and credits — Pretty Presenter™");
    auto *layout = new QVBoxLayout(this);
    auto *split = new QSplitter;
    auto *navigation = new QWidget;
    auto *column = new QVBoxLayout(navigation);
    column->setContentsMargins(0,0,0,0);
    filter->setPlaceholderText("Filter topics");
    filter->setAccessibleName("Filter topics");
    filter->setClearButtonEnabled(true);
    topics->setAccessibleName("Licenses and credits");
    column->addWidget(filter);
    column->addWidget(topics);
    split->addWidget(navigation);
    split->addWidget(reader);
    split->setChildrenCollapsible(false);
    split->setStretchFactor(1,1);
    reader->setAccessibleName("Selected notice");
    reader->document()->setDocumentMargin(14);
    layout->addWidget(split,1);
    layout->addWidget(closeButtons(this));

    auto add = [this](const QString &heading, const QString &body) {
        auto *item = new QListWidgetItem(heading, topics);
        item->setData(Qt::UserRole, body);
        item->setToolTip(heading);
    };
    add("Pretty Presenter™", "Pretty Presenter™ " + qApp->applicationVersion() + "\n\n" + credits +
        "\n\nCopyright © 2026 Alfredo Llaquet-Alsina.\n\nThe application and its YouTube Music extension are free software under the GNU General Public License, version 3.\n\n" + project);
    add("GNU GPL version 3", notice("GPL-3"));
    add("Warranty and trademarks", notice("Product-Notices.txt"));
    add("Qt", QString("Qt %1\n\nCopyright © The Qt Company Ltd and other contributors.\n\n"
        "Pretty Presenter™ uses Qt for the interface, network connections and database access. "
        "On BSD and Linux it also uses Qt D-Bus for playback. The open source libraries are available under the GNU Lesser General Public License, version 3. "
        "Select GNU LGPL version 3 and GNU GPL version 3 for the complete terms.\n\nhttps://www.qt.io/licensing/open-source").arg(qVersion()));
    add("GNU LGPL version 3", notice("LGPL-3"));
    add("SQLite", "SQLite stores the listening history and music encyclopedia. The SQLite authors dedicated the source code to the public domain.\n\nhttps://sqlite.org/copyright.html");
    add("BSD first", principle + "\n\nThe BSD first badge is available under CC0 1.0 Universal.\n\n" + badge);
    add("CC0 1.0 Universal", notice("CC0-1.0"));
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    // Show the notices shipped with the libraries deployed by this installer.
    QDir package(qApp->applicationDirPath());
#ifdef Q_OS_MACOS
    package = QDir(package.absoluteFilePath("../Resources"));
#endif
    const auto includeNotice = [&](const QString &title, const QString &path) {
        QFile file(package.filePath(path));
        if (file.open(QIODevice::ReadOnly)) add(title,QString::fromUtf8(file.readAll()));
    };
    includeNotice("Component sources", "Component sources.txt");
#ifdef Q_OS_WIN
    includeNotice("Inno Setup", "Inno Setup license.txt");
#endif
    const QDir qt(package.filePath("Qt licenses"));
    for (const auto &name : qt.entryList({"*.txt", "*.md"}, QDir::Files | QDir::NoSymLinks))
        includeNotice("Qt — " + QFileInfo(name).completeBaseName(), "Qt licenses/" + name);
#endif
    connect(topics, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        reader->setPlainText(item ? item->data(Qt::UserRole).toString() : "No topics match your search.");
    });
    connect(filter, &QLineEdit::textChanged, this, [this](const QString &text) {
        int first = -1;
        for (int i=0; i<topics->count(); ++i) {
            auto *item = topics->item(i);
            item->setHidden(!item->text().contains(text.trimmed(), Qt::CaseInsensitive));
            if (!item->isHidden() && first < 0) first = i;
        }
        topics->setCurrentRow(first);
    });
    topics->setCurrentRow(0);
    initialSize(this, QSize(820,550));
}

void Licenses::showLicense()
{
    filter->clear();
    topics->setCurrentRow(1);
    reader->moveCursor(QTextCursor::Start);
    showNormal();
    raise();
    activateWindow();
}

bool Licenses::ready() const
{
    for (int i=0; i<topics->count(); ++i)
        if (topics->item(i)->data(Qt::UserRole).toString().isEmpty()) return false;
    return reader->toPlainText().contains("END OF TERMS AND CONDITIONS");
}

AboutPresenter::AboutPresenter(Licenses &licenses)
{
    setWindowTitle("About Pretty Presenter™");
    auto *layout = new QVBoxLayout(this);
    page = new QTextBrowser;
    page->setOpenExternalLinks(true);
    page->setFrameShape(QFrame::NoFrame);
    page->document()->setDocumentMargin(12);
    render();
    layout->addWidget(page);
    auto *buttons = closeButtons(this);
    auto *view = buttons->addButton("View License", QDialogButtonBox::ActionRole);
    connect(view, &QPushButton::clicked, &licenses, &Licenses::showLicense);
    layout->addWidget(buttons);
    initialSize(this, QSize(550,470));
}

void AboutPresenter::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && page) render();
}

void AboutPresenter::render()
{
    const auto color = page->palette().color(QPalette::Base).lightness() < 128 ? "dark" : "light";
    page->setHtml(QString(
        "<table cellspacing='8'><tr><td valign='middle'><img src=':/presenter.png' width='104' height='104'></td>"
        "<td valign='middle'><h2>Pretty Presenter™ %1</h2>Created and directed by <b>Alfredo Llaquet-Alsina</b>.<br>"
        "Implemented by <b>ChatGPT</b>.<br>Qt %2</td></tr>"
        "<tr><td align='center'><a href='%3'><img src=':/about/bsd-first-%4.png' alt='BSD first' width='80' height='80'></a></td>"
        "<td valign='middle'>%5</td></tr></table>"
        "<p><a href='%6'>Pretty Presenter™ on GitHub</a></p>"
        "<p>Free software under the GNU General Public License, version 3.</p>"
        "<p>Copyright © 2026 Alfredo Llaquet-Alsina.</p>"
        "<p>The license grants no right to use the Pretty Presenter™ name or logo to brand derivative products.</p>"
        "<p>Pretty Presenter™ comes without warranty. Keep independent backups of your listening history and music encyclopedia.</p>")
        .arg(qApp->applicationVersion(), qVersion(), badge, color, principle, project));
}
