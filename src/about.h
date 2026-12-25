#pragma once

#include <QDialog>

class QLineEdit;
class QListWidget;
class QTextBrowser;

class Licenses final : public QDialog {
    QLineEdit *filter;
    QListWidget *topics;
    QTextBrowser *reader;

public:
    Licenses();
    void showLicense();
    bool ready() const;
};

class AboutPresenter final : public QDialog {
    QTextBrowser *page = nullptr;
    void changeEvent(QEvent *event) override;
    void render();

public:
    explicit AboutPresenter(Licenses &licenses);
};
