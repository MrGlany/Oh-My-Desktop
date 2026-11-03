#include "commandshortcutdialog.h"
#include "themeutil.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QTimer>
#include <QWindow>
#include <QFontDatabase>

CommandShortcutDialog::CommandShortcutDialog(const QString &directory,QWidget *parent):QDialog(parent){
    setObjectName("CommandShortcutDialog");setWindowTitle("Создать ярлык команды");setFixedWidth(520);setPalette(desktopThemePalette());
    auto font=QFontDatabase::systemFont(QFontDatabase::GeneralFont);if(font.pointSizeF()<10)font.setPointSizeF(10);setFont(font);
    setStyleSheet("QLineEdit, QPlainTextEdit { background: palette(base); color: palette(text); border: 1px solid palette(mid); border-radius: 5px; padding: 4px; } QPushButton { padding: 6px 12px; border-radius: 6px; border: 1px solid palette(mid); background: palette(button); color: palette(button-text); } QPushButton:hover { border-color: palette(highlight); } QPushButton:default { background: palette(highlight); color: palette(highlighted-text); }");
    auto *layout=new QVBoxLayout(this);layout->setContentsMargins(18,18,18,18);layout->setSpacing(10);
    auto *title=new QLabel("Ярлык команды",this);auto titleFont=font;titleFont.setPointSizeF(font.pointSizeF()+4);titleFont.setBold(true);title->setFont(titleFont);layout->addWidget(title);
    auto *form=new QFormLayout;
    m_name=new QLineEdit(this);m_name->setObjectName("CommandName");m_name->setPlaceholderText("Например, Мой сервер");form->addRow("Название:",m_name);
    m_command=new QPlainTextEdit(this);m_command->setObjectName("CommandText");m_command->setFixedHeight(90);m_command->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));m_command->setPlaceholderText("Например: cd ~/project && ./start.sh");form->addRow("Команда (sh):",m_command);
    m_directory=new QLineEdit(directory,this);m_directory->setObjectName("CommandDirectory");form->addRow("Рабочая папка:",m_directory);
    m_terminal=new QCheckBox("Запускать в терминале",this);m_terminal->setObjectName("CommandTerminal");m_terminal->setChecked(true);form->addRow(m_terminal);
    m_keep=new QCheckBox("Оставить терминал открытым после команды",this);m_keep->setObjectName("CommandKeepOpen");m_keep->setChecked(true);form->addRow(m_keep);
    connect(m_terminal,&QCheckBox::toggled,m_keep,&QWidget::setEnabled);
    m_icon=new QLineEdit("utilities-terminal",this);m_icon->setObjectName("CommandIconValue");form->addRow("Значок:",m_icon);layout->addLayout(form);
    auto *icons=new QHBoxLayout;m_preview=new QLabel(this);m_preview->setFixedSize(40,40);icons->addWidget(m_preview);
    auto *file=new QPushButton("Из файла…",this);file->setObjectName("CommandIconFile");icons->addWidget(file);
    auto *app=new QPushButton("Из приложения…",this);app->setObjectName("CommandIconApplication");icons->addWidget(app);layout->addLayout(icons);
    connect(file,&QPushButton::clicked,this,[this]{const QString path=QFileDialog::getOpenFileName(this,"Выбрать значок",QString(),"Изображения (*.png *.svg *.ico *.webp *.jpg *.jpeg *.xpm)",nullptr,QFileDialog::DontUseNativeDialog);if(!path.isEmpty())m_icon->setText(path);});
    connect(app,&QPushButton::clicked,this,[this]{const auto icon=CommandShortcut::chooseApplicationIcon(this);if(!icon.isEmpty())m_icon->setText(icon);});
    connect(m_icon,&QLineEdit::textChanged,this,[this]{preview();});preview();
    auto *hint=new QLabel("Команда выполнится только при открытии ярлыка. Поддерживаются аргументы, && и конвейеры. Настройки можно изменить через ПКМ → Свойства.",this);hint->setWordWrap(true);layout->addWidget(hint);
    auto *error=new QLabel(this);error->setObjectName("CommandError");error->setWordWrap(true);error->setMinimumHeight(error->fontMetrics().lineSpacing()*2);layout->addWidget(error);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,this);buttons->button(QDialogButtonBox::Ok)->setText("Создать");buttons->button(QDialogButtonBox::Ok)->setObjectName("CommandCreate");layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,this,[this,error]{QString text;if(!CommandShortcut::validate(data(),&text)){error->setText(text);error->show();return;}accept();});
    adjustSize();setFixedHeight(sizeHint().height());
    QTimer::singleShot(0,this,[this]{raise();activateWindow();if(windowHandle())windowHandle()->requestActivate();m_name->setFocus();});
}
CommandShortcutData CommandShortcutDialog::data()const {CommandShortcutData d;d.name=m_name->text();d.command=m_command->toPlainText();d.icon=m_icon->text();d.directory=m_directory->text();d.terminal=m_terminal->isChecked();d.keepOpen=m_keep->isChecked();return d;}
void CommandShortcutDialog::preview(){const QString value=m_icon->text();QIcon icon=QFileInfo(value).isAbsolute()?QIcon(value):QIcon::fromTheme(value);if(icon.isNull())icon=QIcon::fromTheme("utilities-terminal");m_preview->setPixmap(icon.pixmap(36,36));}
