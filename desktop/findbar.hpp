#pragma once
#include <QWebEngineFindTextResult>
class FindBar final : public QWidget {
  QLineEdit *input = new QLineEdit(this);
  QLabel *count = new QLabel(this);
  QPushButton *matchCase = nullptr;
  QPointer<QWebEngineView> target;
  QMetaObject::Connection navigation, removed;
  QTimer delay;
  quint64 revision = 0;
  void search(bool backward = false) {
    delay.stop();
    auto serial = ++revision;
    if (!target)
      return;
    auto page = target->page();
    auto text = input->text();
    if (text.isEmpty()) {
      page->findText({});
      count->clear();
      return;
    }
    QWebEnginePage::FindFlags flags;
    if (backward)
      flags |= QWebEnginePage::FindBackward;
    if (matchCase->isChecked())
      flags |= QWebEnginePage::FindCaseSensitively;
    QPointer<FindBar> self = this;
    page->findText(text, flags,
                   [self, serial](const QWebEngineFindTextResult &r) {
                     if (!self || !self->target || serial != self->revision)
                       return;
                     self->count->setText(r.numberOfMatches()
                                              ? QString("%1 of %2")
                                                    .arg(r.activeMatch())
                                                    .arg(r.numberOfMatches())
                                              : QString("No matches"));
                   });
  }
  void finish(bool focus) {
    ++revision;
    delay.stop();
    disconnect(navigation);
    disconnect(removed);
    auto old = target;
    target.clear();
    hide();
    count->clear();
    if (old) {
      old->page()->findText({});
      if (focus && old->isVisible())
        old->setFocus();
    }
  }
  void shortcut(QString key, std::function<void()> fn, bool local = false) {
    auto sc = new QShortcut(QKeySequence(key),
                            local ? static_cast<QWidget *>(this) : win);
    if (local)
      sc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(sc, &QShortcut::activated, this, fn);
  }
  QWebEngineView *focusedPage() {
    auto focus = QApplication::focusWidget();
    for (auto w = focus; w && w->window() == win; w = w->parentWidget())
      if (auto v = qobject_cast<QWebEngineView *>(w);
          v && v->page()->profile() == profile)
        return v;
    if (focus && isAncestorOf(focus) && target)
      return target;
    return view();
  }
  void step(bool back) {
    if (!target || target != focusedPage()) {
      open(back);
      return;
    }
    search(back);
    input->setFocus();
  }

public:
  explicit FindBar(QWidget *parent) : QWidget(parent) {
    setObjectName("findBar");
    setStyleSheet(
        "#findBar{background:#19232f;} #findBar "
        "QPushButton{font-size:14px;min-width:28px;padding:0 4px;} #findBar "
        "QPushButton:checked{background:#37516b;color:white;} #findBar "
        "QLabel{font-size:13px;}");
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(8, 4, 8, 4);
    row->setSpacing(4);
    row->addStretch(1);
    input->setMinimumWidth(54);
    input->setMaximumWidth(360);
    input->setAccessibleName("Find in page");
    input->setPlaceholderText("Find in page");
    row->addWidget(input, 8);
    count->setStyleSheet("background:transparent;");
    count->setAlignment(Qt::AlignCenter);
    count->setMinimumWidth(82);
    row->addWidget(count);
    auto button = [&](QString label, QString name) {
      auto b = new FacetButton(label, this);
      b->setAccessibleName(name);
      b->setToolTip(name);
      b->setAutoDefault(false);
      b->setFixedWidth(36);
      row->addWidget(b);
      return b;
    };
    matchCase = button("Aa", "Match case");
    matchCase->setCheckable(true);
    connect(matchCase, &QPushButton::toggled, this, [this] {
      if (target)
        target->page()->findText({});
      search();
      input->setFocus();
    });
    connect(button("↑", "Previous match"), &QPushButton::clicked, this,
            [this] { step(true); });
    connect(button("↓", "Next match"), &QPushButton::clicked, this,
            [this] { step(false); });
    connect(button("×", "Close find bar"), &QPushButton::clicked, this,
            [this] { finish(true); });
    delay.setSingleShot(true);
    connect(&delay, &QTimer::timeout, this, [this] { search(); });
    connect(input, &QLineEdit::textChanged, this, [this] {
      ++revision;
      count->clear();
      if (input->text().isEmpty())
        search();
      else
        delay.start(100);
    });
    for (QString k : {"Return", "Enter"}) {
      shortcut(k, [this] { step(false); }, true);
      shortcut("Shift+" + k, [this] { step(true); }, true);
    }
    for (QString k : {"F3", "Ctrl+G"}) {
      shortcut(k, [this] { step(false); });
      shortcut("Shift+" + k, [this] { step(true); });
    }
    shortcut("Escape", [this] { finish(true); }, true);
    connect(tabs, &QTabWidget::currentChanged, this, [this] {
      if (target)
        finish(false);
    });
    hide();
  }
  void open(bool back = false) {
    auto v = focusedPage();
    if (!v)
      return;
    if (v != target) {
      finish(false);
      target = v;
      navigation = connect(v, &QWebEngineView::loadStarted, this,
                           [this] { finish(false); });
      removed = connect(v, &QObject::destroyed, this, [this] {
        target.clear();
        finish(false);
      });
      show();
      search(back);
    }
    input->setFocus();
    input->selectAll();
  }
};