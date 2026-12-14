#pragma once
namespace tabSearch {
class SearchField final : public QLineEdit {
public:
  QListWidget *results = nullptr;

protected:
  void keyPressEvent(QKeyEvent *event) override {
    const int key = event->key();
    if ((key == Qt::Key_Up || key == Qt::Key_Down) &&
        event->modifiers() == Qt::NoModifier) {
      int n = results->count();
      if (n)
        results->setCurrentRow(
            (results->currentRow() + (key == Qt::Key_Down ? 1 : -1) + n) % n);
      event->accept();
      return;
    }
    QLineEdit::keyPressEvent(event);
  }
};
static void open() {
  QDialog box(win);
  box.setWindowTitle("Search tabs");
  box.resize(qMin(win->width() - 24, 600), qMin(win->height() - 24, 440));
  QVBoxLayout layout(&box);
  layout.setContentsMargins(16, 16, 16, 16);
  layout.setSpacing(10);
  SearchField input;
  input.setAccessibleName("Search open tabs");
  input.setPlaceholderText("Search by title, address or group");
  input.setClearButtonEnabled(true);
  QLabel count;
  QListWidget list;
  input.results = &list;
  list.setAccessibleName("Matching tabs");
  list.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list.setTextElideMode(Qt::ElideMiddle);
  list.setUniformItemSizes(true);
  list.setStyleSheet(
      "QListWidget{border:none} "
      "QListWidget::item{padding:8px;border-radius:6px} "
      "QListWidget::item:selected{background:#44352e;color:#ffae84}");
  layout.addWidget(&input);
  layout.addWidget(&count);
  layout.addWidget(&list, 1);
  auto update = [&] {
    const auto terms = input.text().simplified().split(' ', Qt::SkipEmptyParts);
    list.clear();
    for (int i = 0; i < tabs->count(); ++i) {
      auto w = tabs->widget(i);
      auto v = qobject_cast<QWebEngineView *>(w);
      const QUrl u(tabUrl(i));
      const auto address = daily::webPage(u)
                               ? u.toDisplayString(QUrl::RemoveUserInfo)
                               : QString();
      auto title = v ? v->title().simplified() : QString();
      if (title.isEmpty())
        title = tabs->tabText(i).replace("&&", "&").simplified();
      QStringList meta;
      auto group = w->property("group").toString().simplified();
      if (!group.isEmpty())
        meta << group;
      if (i == tabs->currentIndex())
        meta << "Current";
      if (w->property("pinned").toBool())
        meta << "Pinned";
      if (w->property("pendingUrl").isValid())
        meta << "Not loaded";
      if (v && v->page()->isAudioMuted())
        meta << "Muted";
      else if (v && v->page()->recentlyAudible())
        meta << "Playing audio";
      if (!address.isEmpty())
        meta << address;
      auto text = title + "\n" + meta.join("  ·  ");
      if (!std::all_of(terms.cbegin(), terms.cend(), [&](const QString &s) {
            return text.contains(s, Qt::CaseInsensitive);
          }))
        continue;
      auto item = new QListWidgetItem(tabs->tabIcon(i), text, &list);
      item->setData(Qt::UserRole, w->property("id"));
    }
    int n = list.count();
    if (n)
      list.setCurrentRow(0);
    count.setText(!n       ? "No matching tabs"
                  : n == 1 ? "1 matching tab"
                           : QString("%1 matching tabs").arg(n));
  };
  auto choose = [&] {
    if (list.currentItem())
      box.accept();
  };
  QObject::connect(&input, &QLineEdit::textChanged, &box, update);
  QObject::connect(&input, &QLineEdit::returnPressed, &box, choose);
  QObject::connect(&list, &QListWidget::itemClicked, &box, choose);
  QObject::connect(&list, &QListWidget::itemActivated, &box, choose);
  update();
  input.setFocus();
  if (box.exec() != QDialog::Accepted || !list.currentItem())
    return;
  auto id = list.currentItem()->data(Qt::UserRole);
  if (!id.isValid())
    return;
  for (int i = 0; i < tabs->count(); ++i)
    if (tabs->widget(i)->property("id") == id) {
      tabs->setCurrentIndex(i);
      if (view())
        view()->setFocus();
      return;
    }
}
static void install() {
  auto a = new QAction("Search tabs…", win);
  a->setObjectName("searchTabsAction");
  a->setShortcut(QKeySequence("Ctrl+Shift+A"));
  win->addAction(a);
  QObject::connect(a, &QAction::triggered, win, open);
}
} // namespace tabSearch
