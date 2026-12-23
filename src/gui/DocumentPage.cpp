#include "DocumentPage.h"
#include "core/SpecExport.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSplitter>
#include <QVBoxLayout>

namespace rm {

DocumentPage::DocumentPage(Project &project, QWidget *parent) : Page(project, parent)
{
    m_heading = new QLabel;
    QFont bold = m_heading->font();
    bold.setBold(true);
    m_heading->setFont(bold);
    m_withGuidance = new QCheckBox(tr("Include guidance in empty sections"));
    m_withGuidance->setChecked(true);
    m_withGuidance->setToolTip(tr("Prints what MIL-STD-498 asks for in every section that is still empty,\n"
                                  "so that the document can be completed in Word."));
    m_export = new QPushButton;
    auto *bar = new QHBoxLayout;
    bar->addWidget(m_heading, 1);
    bar->addWidget(m_withGuidance);
    bar->addWidget(m_export);

    m_sections = new QListWidget;
    m_guidance = new QLabel;
    m_guidance->setWordWrap(true);
    m_guidance->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_text = makeTextEdit(8);
    auto *right = new QWidget;
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->addWidget(m_guidance);
    rightLayout->addWidget(m_text, 1);
    auto *splitter = new QSplitter;
    splitter->addWidget(m_sections);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    splitter->setChildrenCollapsible(false);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(splitter, 1);

    connect(m_sections, &QListWidget::currentRowChanged, this, &DocumentPage::loadSection);
    connect(m_text, &QPlainTextEdit::textChanged, this, &DocumentPage::store);
    connect(m_export, &QPushButton::clicked, this, &DocumentPage::exportRequested);
}

bool DocumentPage::guidance() const
{
    return m_withGuidance->isChecked();
}

QString DocumentPage::componentCode() const
{
    return m_scope.isEmpty() && !m_project.components.isEmpty() ? m_project.components.first().code : m_scope;
}

void DocumentPage::refresh()
{
    const Component *c = m_project.component(componentCode());
    if (!c)
        return;
    const SpecKind kind = specKindFor(c->kind);
    m_heading->setText(tr("%1 for %2 (%3)").arg(specLongName(kind), c->name, c->code));
    m_export->setText(tr("Export %1 to Word…").arg(specName(kind)));
    {
        const QScopedValueRollback<bool> guard(m_loading, true);
        const int row = m_sections->currentRow();
        m_sections->clear();
        for (const Section &s : specSections()) {
            auto *item = new QListWidgetItem(QString((s.level - 1) * 4, u' ') + s.number + u' ' + s.title(kind), m_sections);
            item->setData(Qt::UserRole, s.key);
            if (s.role == SectionRole::Container)
                item->setFlags(Qt::NoItemFlags);
        }
        m_sections->setCurrentRow(row < 0 ? 1 : row);
        markSections();
    }
    loadSection();
}

void DocumentPage::markSections()
{
    const Component *c = m_project.component(componentCode());
    for (int i = 0; c && i < m_sections->count(); ++i) {
        QListWidgetItem *item = m_sections->item(i);
        QFont f = item->font();
        f.setBold(!c->sections.value(item->data(Qt::UserRole).toString()).trimmed().isEmpty());
        item->setFont(f);
    }
}

void DocumentPage::loadSection()
{
    const QListWidgetItem *item = m_sections->currentItem();
    const Component *c = m_project.component(componentCode());
    const Section *s = item ? findSection(item->data(Qt::UserRole).toString()) : nullptr;
    if (m_loading || !c || !s)
        return;
    const QScopedValueRollback<bool> guard(m_loading, true);
    QString help = s->guidance;
    if (s->holdsRequirements()) {
        int count = 0;
        for (const Requirement &r : std::as_const(m_project.requirements))
            count += r.component == c->code && r.type == s->key;
        help += u'\n' + tr("%n requirement(s) will be listed after the text below.", nullptr, count);
    }
    m_guidance->setText(help);
    m_text->setPlaceholderText(defaultSectionText(m_project, *c, s->key));
    m_text->setPlainText(c->sections.value(s->key));
}

void DocumentPage::store()
{
    const QListWidgetItem *item = m_sections->currentItem();
    Component *c = m_project.component(componentCode());
    if (m_loading || !item || !c)
        return;
    const QString key = item->data(Qt::UserRole).toString();
    if (m_text->toPlainText().trimmed().isEmpty())
        c->sections.remove(key);
    else
        c->sections[key] = m_text->toPlainText();
    markSections();
    emit modified(c->code + u'/' + key);
}

} // namespace rm
