#include "appearance.h"
#include "panel.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFontDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include "storage.h"
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
auto number(int low,int high)
{
    auto *input = new QSpinBox;
    input->setRange(low,high);
    input->setKeyboardTracking(false);
    return input;
}

class LayoutEditor final : public QWidget {
    Panel &panel;
    QComboBox *layouts = new QComboBox;
    QComboBox *fields = new QComboBox;
    QCheckBox *edit = new QCheckBox("Move and resize elements on the panel");
    QCheckBox *adaptive = new QCheckBox("Pick an accent color from the cover");
    QCheckBox *visible = new QCheckBox("Show this element");
    QCheckBox *centered = new QCheckBox("Center the text");
    QSpinBox *widthBox = number(180,8192), *heightBox = number(55,8192);
    QSpinBox *opacity = number(10,100), *margin = number(0,24);
    QSpinBox *x = number(0,8192), *y = number(0,8192);
    QSpinBox *widthField = number(1,8192), *heightField = number(1,8192);
    bool filling = false;
    Element &field() { return panel.design.elements[panel.selection]; }
    void updateChoices(QString selected = {})
    {
        layouts->clear();
        layouts->addItems(Design::presets());
        auto saved = PresenterSettings().value("savedLayouts").toMap();
        for (auto it=saved.cbegin();it!=saved.cend();++it) layouts->addItem(it.key());
        layouts->setCurrentIndex(selected.isEmpty() ? 1 : layouts->findText(selected));
    }
    void sync()
    {
        if (filling) return;
        filling = true;
        auto &d = panel.design;
        widthBox->setValue(panel.width());
        heightBox->setValue(panel.height());
        margin->setValue(d.margin);
        opacity->setValue(d.opacity);
        adaptive->setChecked(d.adapt);
        edit->setChecked(panel.editing);
        fields->setCurrentIndex(panel.selection);
        visible->setChecked(field().visible);
        centered->setChecked(field().center);
        int w = panel.width()-2*d.margin, h = panel.height()-2*d.margin;
        x->setMaximum(w-1); y->setMaximum(h-1);
        const auto bounds = panel.fieldBox(field(),true);
        x->setValue(bounds.x()-d.margin);
        y->setValue(bounds.y()-d.margin);
        widthField->setMaximum(w-x->value());
        heightField->setMaximum(h-y->value());
        widthField->setValue(bounds.width());
        heightField->setValue(bounds.height());
        filling = false;
    }
    void redraw()
    {
        panel.update();
        emit panel.changed();
    }
    void pickColor(QColor &value)
    {
        auto choice = QColorDialog::getColor(value.isValid()?value:Qt::white,this);
        if (choice.isValid()) { value = choice; redraw(); }
    }
public:
    explicit LayoutEditor(Panel &owner) : panel(owner)
    {
        auto *form = new QFormLayout(this);
        form->setRowWrapPolicy(QFormLayout::WrapLongRows);
        const auto row = [](QList<QWidget*> controls) {
            auto *layout = new QHBoxLayout;
            for (auto *item : controls) layout->addWidget(item);
            return layout;
        };
        auto button = [this](QString title, auto fn) {
            auto *b = new QPushButton(title);
            connect(b,&QPushButton::clicked,this,fn);
            return b;
        };
        auto *hint = new QLabel("Changes appear immediately. Save a layout by name to keep a copy before loading another one.");
        hint->setWordWrap(true);
        form->addRow(hint);
        updateChoices();
        auto *load = button("Load",[this] {
            auto i = layouts->currentIndex();
            if (i<0) return;
            if (i<Design::presets().size()) panel.setDesign(Design::preset(i));
            else panel.setDesign(Design::readSaved(PresenterSettings().value("savedLayouts").toMap().value(layouts->currentText()).toByteArray()));
            panel.show();
        });
        auto *save = button("Save as…",[this] {
            auto name = QInputDialog::getText(this,"Save layout","Layout name").trimmed();
            if (name.isEmpty()) return;
            if (Design::presets().contains(name,Qt::CaseInsensitive)) {
                QMessageBox::information(this,"Save layout","Choose a name other than one of the four built-in layouts.");
                return;
            }
            auto values = PresenterSettings().value("savedLayouts").toMap();
            if (values.contains(name) && QMessageBox::question(this,"Save layout","Replace the saved layout “"+name+"”?")!=QMessageBox::Yes) return;
            values.insert(name,panel.design.serializeSaved());
            PresenterSettings().setValue("savedLayouts",values);
            updateChoices(name);
        });
        auto *remove = button("Delete…",[this] {
            auto name = layouts->currentText();
            auto values = PresenterSettings().value("savedLayouts").toMap();
            if (!values.contains(name)) return;
            if (QMessageBox::question(this,"Delete layout","Delete the saved layout “"+name+"”?")!=QMessageBox::Yes) return;
            values.remove(name);
            PresenterSettings().setValue("savedLayouts",values);
            updateChoices();
        });
        remove->setEnabled(false);
        connect(layouts,&QComboBox::currentIndexChanged,this,[remove](int i){remove->setEnabled(i>=Design::presets().size());});
        form->addRow("Layout",row({layouts,load,save,remove}));
        form->addRow("Width and height",row({widthBox,heightBox}));
        form->addRow("Inside margin",margin);
        opacity->setSuffix("%");
        form->addRow("Background opacity",opacity);
        form->addRow("Colors",row({button("Background…",[this]{pickColor(panel.design.background);}),
            button("Accent…",[this]{adaptive->setChecked(false);pickColor(panel.design.accent);})}));
        form->addRow(adaptive);
        auto *group = new QGroupBox("Individual elements");
        auto *items = new QFormLayout(group);
        items->setRowWrapPolicy(QFormLayout::WrapLongRows);
        items->addRow(edit);
        auto *guide = new QLabel("Drag an element to move it. Drag its lower right corner to resize it. You can also use the numbers below, in pixels from the inside margin.");
        guide->setWordWrap(true);
        items->addRow(guide);
        for (const auto &elem : panel.design.elements) fields->addItem(elem.name);
        items->addRow("Element",fields);
        items->addRow(visible);
        items->addRow("Left and top",row({x,y}));
        items->addRow("Width and height",row({widthField,heightField}));
        items->addRow("Appearance",row({button("Font…",[this]{
            bool ok;
            auto font=QFontDialog::getFont(&ok,field().font,this);
            if (ok) {field().font=font; redraw();}
        }),button("Color…",[this]{pickColor(field().ink);}),
            button("Use panel colors",[this]{field().ink=QColor();redraw();})}));
        items->addRow(centered);
        form->addRow(group);
        connect(&panel,&Panel::changed,this,[this]{sync();});
        connect(fields,&QComboBox::currentIndexChanged,this,[this](int i){if (!filling) {panel.select(i); sync();}});
        for (auto *input : {widthBox,heightBox}) connect(input,&QSpinBox::valueChanged,this,[this]{
            if (!filling) panel.resize(widthBox->value(),heightBox->value());
        });
        for (auto *input : {margin,opacity}) connect(input,&QSpinBox::valueChanged,this,[this]{
            if (filling) return;
            panel.design.opacity = opacity->value();
            panel.design.margin = margin->value();
            redraw();
        });
        for (auto *input : {x,y,widthField,heightField}) connect(input,&QSpinBox::valueChanged,this,[this]{
            if (filling) return;
            panel.startMovingField(panel.selection);
            double w = panel.width()-2*panel.design.margin, h = panel.height()-2*panel.design.margin;
            field().box = QRectF(x->value()/w,y->value()/h,qMin(double(widthField->value()),w-x->value())/w,
                                   qMin(double(heightField->value()),h-y->value())/h);
            redraw();
        });
        for (auto *input : {visible,adaptive,centered,edit}) connect(input,&QCheckBox::toggled,this,[this]{
            if (filling) return;
            panel.design.adapt = adaptive->isChecked();
            field().visible = visible->isChecked();
            field().center = centered->isChecked();
            panel.setEditing(edit->isChecked());
            if (panel.editing) panel.show();
            redraw();
        });
        sync();
    }
};
}

QWidget *appearanceEditor(Panel &panel)
{
    auto *scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(new LayoutEditor(panel));
    return scroll;
}
