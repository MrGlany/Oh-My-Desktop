#pragma once
#include "commandshortcut.h"
#include <QDialog>
class QLineEdit;
class QPlainTextEdit;
class QCheckBox;
class QLabel;
class CommandShortcutDialog:public QDialog {
public:
    explicit CommandShortcutDialog(const QString &directory,QWidget *parent=nullptr);
    CommandShortcutData data() const;
private:
    void preview();
    QLineEdit *m_name,*m_icon,*m_directory;
    QPlainTextEdit *m_command;
    QCheckBox *m_terminal,*m_keep;
    QLabel *m_preview;
};
