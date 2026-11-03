#include "filepropertiesdialog.h"
#include "desktopconstants.h"
#include "applicationicons.h"
#include "commandshortcut.h"
#include <QCheckBox>
#include <QPlainTextEdit>
#include "themeutil.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QSaveFile>
#include <QImageReader>
#include <QFileIconProvider>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPushButton>
#include <QTextStream>
#include <QVBoxLayout>
#include <sys/stat.h>

static QString fileIdentity(const QString &path){struct stat s{};if(::lstat(QFile::encodeName(path).constData(),&s)!=0)return {};return QString::number(s.st_dev)+":"+QString::number(s.st_ino);}

static QString humanSize(qint64 bytes)
{
    const QLocale locale = QLocale::system();
    if (bytes < 1024LL)
        return QString("%1 bytes").arg(locale.toString(bytes));
    if (bytes < 1024LL * 1024)
        return QString("%1 KB (%2 bytes)")
            .arg(locale.toString(bytes / 1024.0, 'f', 1))
            .arg(locale.toString(bytes));
    if (bytes < 1024LL * 1024 * 1024)
        return QString("%1 MB (%2 bytes)")
            .arg(locale.toString(bytes / (1024.0 * 1024), 'f', 1))
            .arg(locale.toString(bytes));
    return QString("%1 GB (%2 bytes)")
        .arg(locale.toString(bytes / (1024.0 * 1024 * 1024), 'f', 2))
        .arg(locale.toString(bytes));
}

FilePropertiesDialog::FilePropertiesDialog(const QFileInfo &info, QWidget *parent)
    : QDialog(parent, Qt::Dialog)
    , m_info(info)
    , m_isDesktopEntry(info.suffix().compare("desktop", Qt::CaseInsensitive) == 0)
{
    m_fileIdentity=fileIdentity(info.absoluteFilePath());
    setWindowTitle("Свойства");
    setPalette(desktopThemePalette());
    setObjectName("PropertiesDialog");
    setFixedWidth(kPropertiesDialogWidth);
    setSizeGripEnabled(false);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *banner = new QFrame(this);
    banner->setObjectName("PropBanner");
    banner->setFixedHeight(kPropertiesDialogBannerHeight);
    {
        auto *bl = new QHBoxLayout(banner);
        bl->setContentsMargins(10, 6, 10, 6);
        bl->setSpacing(10);

        auto *iconLbl = new QLabel(banner);

        m_iconPreview=iconLbl;m_iconPreview->setObjectName("DesktopIconPreview");
        m_customIcon=m_originalCustomIcon=ApplicationIcons::instance()->overridePath(m_info);
        connect(ApplicationIcons::instance(),&ApplicationIcons::changed,this,[this](const QString &path){if(path==m_info.absoluteFilePath())updateIconPreview();});
        updateIconPreview();

        auto *nameLbl = new QLabel(info.fileName(), banner);
        nameLbl->setObjectName("PropBannerText");
        nameLbl->setWordWrap(true);

        bl->addWidget(iconLbl);
        bl->addWidget(nameLbl, 1);
    }
    root->addWidget(banner);

    auto *content = new QWidget(this);
    content->setObjectName("PropContent");
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(kPropertiesDialogContentMargins, 6, kPropertiesDialogContentMargins, 6);
    contentLayout->setSpacing(6);

    QMimeDatabase mimeDb;
    QString typeStr;
    if (info.isDir()) {
        typeStr = "Папка";
    } else {
        const auto mime = mimeDb.mimeTypeForFile(info);
        typeStr = mime.comment().isEmpty() ? mime.name() : mime.comment();
    }

    auto *infoGroup = new QGroupBox("Общие", content);
    auto *form = new QFormLayout(infoGroup);
    form->setContentsMargins(kPropertiesDialogContentMargins, 6, kPropertiesDialogContentMargins, 6);
    form->setSpacing(3);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    auto addRow = [&](const QString &label, const QString &value) {
        auto *v = new QLabel(value, infoGroup);
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        v->setWordWrap(true);
        form->addRow(label, v);
    };

    addRow("Тип:",     typeStr);
    addRow("Расположение:", info.absolutePath());
    if (!info.isDir())
        addRow("Размер:", humanSize(info.size()));
    addRow("Создан:",  QLocale::system().toString(info.birthTime(),     QLocale::ShortFormat));
    addRow("Изменён:", QLocale::system().toString(info.lastModified(),  QLocale::ShortFormat));
    contentLayout->addWidget(infoGroup);

    if (m_isDesktopEntry) {
        auto *launcherGroup = new QGroupBox("Ярлык приложения", content);
        auto *launcherForm = new QFormLayout(launcherGroup);
        launcherForm->setContentsMargins(8, 6, 8, 6);
        launcherForm->setSpacing(4);
        launcherForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

        m_nameEdit = new QLineEdit(launcherGroup);
        m_execEdit = new QLineEdit(launcherGroup);
        m_iconEdit = new QLineEdit(launcherGroup);
        m_nameEdit->setObjectName("LauncherName");m_execEdit->setObjectName("LauncherCommand");m_iconEdit->setObjectName("LauncherIcon");

        launcherForm->addRow("Название:", m_nameEdit);
        launcherForm->addRow("Команда:", m_execEdit);
        launcherForm->addRow("Значок:", m_iconEdit);
        contentLayout->addWidget(launcherGroup);

        loadDesktopEntryFields();
        if(m_isCommand){
            CommandShortcutData data;QString error;
            if(CommandShortcut::decode(m_originalEntry,&data,&error)){
                setFixedWidth(520);
                m_execEdit->hide();if(auto *label=launcherForm->labelForField(m_execEdit))label->hide();
                m_commandEdit=new QPlainTextEdit(data.command,launcherGroup);m_commandEdit->setObjectName("LauncherShellCommand");m_commandEdit->setFixedHeight(70);launcherForm->addRow("Команда (sh):",m_commandEdit);m_originalFields[1]=data.command;
                m_directoryEdit=new QLineEdit(data.directory,launcherGroup);m_directoryEdit->setObjectName("LauncherDirectory");launcherForm->addRow("Рабочая папка:",m_directoryEdit);
                m_terminalEdit=new QCheckBox("Запускать в терминале",launcherGroup);m_terminalEdit->setObjectName("LauncherTerminal");m_terminalEdit->setChecked(data.terminal);launcherForm->addRow(m_terminalEdit);
                m_keepEdit=new QCheckBox("Оставить терминал открытым",launcherGroup);m_keepEdit->setObjectName("LauncherKeepOpen");m_keepEdit->setChecked(data.keepOpen);m_keepEdit->setEnabled(data.terminal);launcherForm->addRow(m_keepEdit);
                connect(m_terminalEdit,&QCheckBox::toggled,m_keepEdit,&QWidget::setEnabled);
                m_originalFields<<data.directory<<(data.terminal?"true":"false")<<(data.keepOpen?"true":"false");
            }
        }
        connect(m_iconEdit,&QLineEdit::textChanged,this,[this]{updateIconPreview();});
        updateIconPreview();
    }

    auto *iconGroup=new QGroupBox("Значок на рабочем столе",content);
    auto *iconRow=new QGridLayout(iconGroup);
    auto *choose=new QPushButton("Выбрать картинку…",iconGroup);choose->setObjectName("ChooseDesktopIcon");
    auto *automatic=new QPushButton("Автоматически",iconGroup);automatic->setObjectName("ResetDesktopIcon");
    iconRow->addWidget(choose,0,0);iconRow->addWidget(automatic,0,1);
    if(m_isDesktopEntry){
        auto *application=new QPushButton("Из приложения…",iconGroup);application->setObjectName("ChooseApplicationIcon");iconRow->addWidget(application,1,0,1,2);
        connect(application,&QPushButton::clicked,this,[this]{const QString icon=CommandShortcut::chooseApplicationIcon(this);if(!icon.isEmpty()){m_customIcon.clear();m_iconEdit->setText(icon);updateIconPreview();}});
    }
    connect(choose,&QPushButton::clicked,this,[this]{
        const QString path=QFileDialog::getOpenFileName(this,"Значок рабочего стола",QString(),"Изображения (*.png *.svg *.ico *.webp *.jpg *.jpeg *.xpm)",nullptr,QFileDialog::DontUseNativeDialog);
        if(!path.isEmpty()){m_customIcon=path;updateIconPreview();}
    });
    connect(automatic,&QPushButton::clicked,this,[this]{m_customIcon.clear();updateIconPreview();});
    contentLayout->addWidget(iconGroup);

    auto *permGroup = new QGroupBox("Права доступа", content);
    {
        auto *pg = new QGridLayout(permGroup);
        pg->setContentsMargins(8, 6, 8, 6);
        pg->setSpacing(0);
        pg->setColumnMinimumWidth(0, 52);

        const char *headers[] = { "Чтение", "Запись", "Exec" };
        for (int c = 0; c < 3; ++c) {
            auto *h = new QLabel(headers[c], permGroup);
            h->setAlignment(Qt::AlignCenter);
            pg->addWidget(h, 0, c + 1);
        }

        struct PermRow { const char *label; QFile::Permission r, w, x; };
        const PermRow prows[] = {
            { "Владелец",  QFile::ReadOwner,  QFile::WriteOwner,  QFile::ExeOwner  },
            { "Группа",  QFile::ReadGroup,  QFile::WriteGroup,  QFile::ExeGroup  },
            { "Остальные", QFile::ReadOther,  QFile::WriteOther,  QFile::ExeOther  },
        };

        const QFile::Permissions perms = QFile::permissions(info.absoluteFilePath());
        for (int i = 0; i < 3; ++i) {
            pg->addWidget(new QLabel(prows[i].label, permGroup), i + 1, 0);
            const QFile::Permission cols[] = { prows[i].r, prows[i].w, prows[i].x };
            for (int j = 0; j < 3; ++j) {
                const bool on = bool(perms & cols[j]);
                auto *lbl = new QLabel(on ? "✓" : "–", permGroup);
                lbl->setAlignment(Qt::AlignCenter);
                lbl->setStyleSheet(on
                    ? "color: #00c800; font-weight: bold;"
                    : "color: #808080;");
                pg->addWidget(lbl, i + 1, j + 1);
            }
        }
    }
    contentLayout->addWidget(permGroup);

    auto *btnBox=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Apply|QDialogButtonBox::Cancel,content);
    connect(btnBox->button(QDialogButtonBox::Apply),&QPushButton::clicked,this,[this]{saveChanges();});
    connect(btnBox,&QDialogButtonBox::accepted,this,[this]{if(saveChanges())accept();});
    connect(btnBox,&QDialogButtonBox::rejected,this,&QDialog::reject);
    contentLayout->addWidget(btnBox);

    root->addWidget(content);
    if(m_isCommand){adjustSize();setFixedHeight(sizeHint().height());}
}

void FilePropertiesDialog::updateIconPreview()
{
    if(!m_iconPreview)return;
    QIcon icon;
    if(!m_customIcon.isEmpty()){
        QImageReader reader(m_customIcon);
        if(reader.canRead()&&reader.size().width()<=8192&&reader.size().height()<=8192)icon=QIcon(m_customIcon);
    }else{
        if(m_iconEdit&&!m_iconEdit->text().isEmpty())icon=QFileInfo(m_iconEdit->text()).isAbsolute()?QIcon(m_iconEdit->text()):QIcon::fromTheme(m_iconEdit->text());
        if(icon.isNull())icon=ApplicationIcons::instance()->icon(m_info,true);
    }
    if(icon.isNull()){QFileIconProvider provider;icon=provider.icon(m_info);}
    m_iconPreview->setPixmap(icon.pixmap(32,32));
}
bool FilePropertiesDialog::saveChanges()
{
    if(m_fileIdentity.isEmpty()||fileIdentity(m_info.absoluteFilePath())!=m_fileIdentity){QMessageBox::warning(this,"Файл изменился","Файл был удалён или заменён. Откройте свойства снова.");return false;}
    const QByteArray beforeEntry=m_originalEntry;
    if(!saveDesktopEntryFields())return false;
    const bool entryChanged=beforeEntry!=m_originalEntry;
    if(m_customIcon!=m_originalCustomIcon||(entryChanged&&!m_customIcon.isEmpty())){
        if(!ApplicationIcons::instance()->setOverride(QFileInfo(m_info.absoluteFilePath()),m_customIcon)){
            QMessageBox::warning(this,"Значок","Не удалось сохранить значок. Выберите доступную картинку.");return false;
        }
        m_originalCustomIcon=m_customIcon;
    }
    if(entryChanged)ApplicationIcons::instance()->invalidate(m_info);
    return true;
}

void FilePropertiesDialog::loadDesktopEntryFields()
{
    if (!m_isDesktopEntry || !m_nameEdit || !m_execEdit || !m_iconEdit)
        return;

    QFile file(m_info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    m_originalEntry=file.readAll();file.seek(0);
    m_isCommand=CommandShortcut::managed(m_originalEntry);
    QTextStream in(&file);
    bool inDesktopEntry = false;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith('[')) {
            inDesktopEntry = (line == "[Desktop Entry]");
            continue;
        }
        if (!inDesktopEntry || line.startsWith('#') || !line.contains('='))
            continue;

        const int split = line.indexOf('=');
        const QString key = line.left(split).trimmed();
        const QString value = line.mid(split + 1).trimmed();

        if (key == "Name") m_nameEdit->setText(value);
        else if (key == "Exec") m_execEdit->setText(value);
        else if (key == "Icon") m_iconEdit->setText(value);
    }
    if(m_isCommand){CommandShortcutData data;QString error;if(CommandShortcut::decode(m_originalEntry,&data,&error)){m_nameEdit->setText(data.name);m_execEdit->setText(data.command);m_iconEdit->setText(data.icon);}}
    m_originalFields={m_nameEdit->text(),m_execEdit->text(),m_iconEdit->text()};
}

bool FilePropertiesDialog::saveDesktopEntryFields()
{
    if (!m_isDesktopEntry || !m_nameEdit || !m_execEdit || !m_iconEdit)
        return true;

    const QString execText=m_commandEdit?m_commandEdit->toPlainText():m_execEdit->text();
    QStringList fields{m_nameEdit->text(),execText,m_iconEdit->text()};
    if(m_isCommand&&m_directoryEdit)fields<<m_directoryEdit->text()<<(m_terminalEdit->isChecked()?"true":"false")<<(m_keepEdit->isChecked()?"true":"false");
    if(fields==m_originalFields)return true;
    if(QFileInfo(m_info.absoluteFilePath()).isSymLink()){
        QMessageBox::warning(this,"Ярлык приложения","Поля ссылки нельзя менять в исходном приложении. Для своего значка используйте «Выбрать картинку» ниже.");return false;
    }
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Ярлык приложения", "Название не может быть пустым.");
        return false;
    }

    QFile file(m_info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ярлык приложения", "Не удалось открыть ярлык для редактирования.");
        return false;
    }
    if(file.readAll()!=m_originalEntry){QMessageBox::warning(this,"Ярлык изменился","Файл изменился. Закройте свойства и откройте их снова.");return false;}
    file.seek(0);
    QStringList lines;
    QTextStream in(&file);
    while (!in.atEnd())
        lines << in.readLine();
    file.close();

    bool inDesktopEntry = false;
    bool foundName = false;
    bool foundExec = false;
    bool foundIcon = false;

    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed.startsWith('[')) {
            if (inDesktopEntry)
                break;
            inDesktopEntry = (trimmed == "[Desktop Entry]");
            continue;
        }
        if (!inDesktopEntry || trimmed.startsWith('#') || !trimmed.contains('='))
            continue;

        const int split = trimmed.indexOf('=');
        const QString key = trimmed.left(split).trimmed();
        if (key == "Name") {
            lines[i] = "Name=" + m_nameEdit->text().trimmed();
            foundName = true;
        } else if (key == "Exec") {
            lines[i] = "Exec=" + m_execEdit->text().trimmed();
            foundExec = true;
        } else if (key == "Icon") {
            lines[i] = "Icon=" + m_iconEdit->text().trimmed();
            foundIcon = true;
        }
    }

    int desktopEntryEnd = -1;
    inDesktopEntry = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed == "[Desktop Entry]") {
            inDesktopEntry = true;
            desktopEntryEnd = i + 1;
            continue;
        }
        if (inDesktopEntry && trimmed.startsWith('[')) {
            desktopEntryEnd = i;
            break;
        }
        if (inDesktopEntry)
            desktopEntryEnd = i + 1;
    }

    if (desktopEntryEnd < 0) {
        lines.prepend("[Desktop Entry]");
        desktopEntryEnd = 1;
    }
    if (!foundName) lines.insert(desktopEntryEnd++, "Name=" + m_nameEdit->text().trimmed());
    if (!foundExec) lines.insert(desktopEntryEnd++, "Exec=" + m_execEdit->text().trimmed());
    if (!foundIcon) lines.insert(desktopEntryEnd++, "Icon=" + m_iconEdit->text().trimmed());

    QByteArray updated=(lines.join('\n')+'\n').toUtf8();
    if(m_isCommand){
        if(!m_directoryEdit){QMessageBox::warning(this,"Ярлык команды","Команда повреждена. Изменения не сохранены.");return false;}
        CommandShortcutData data;data.name=m_nameEdit->text();data.command=execText;data.icon=m_iconEdit->text();data.directory=m_directoryEdit->text();data.terminal=m_terminalEdit->isChecked();data.keepOpen=m_keepEdit->isChecked();
        QString error;if(!CommandShortcut::validate(data,&error)){QMessageBox::warning(this,"Ярлык команды",error);return false;}
        updated=CommandShortcut::encode(data,m_originalEntry);
    }
    QSaveFile output(m_info.absoluteFilePath());
    if(!output.open(QIODevice::WriteOnly)||!output.setPermissions(QFile::permissions(m_info.absoluteFilePath()))||output.write(updated)!=updated.size()||!output.commit()){
        QMessageBox::warning(this,"Ярлык приложения","Не удалось сохранить изменения. Исходный файл сохранён.");return false;
    }
    m_fileIdentity=fileIdentity(m_info.absoluteFilePath());
    m_originalEntry=updated;m_originalFields=fields;

    return true;
}
