#pragma once
#include <QWebEngineCookieStore>
extern "C" bool history_remove(const char *, void *,
                               void (*)(void *, const char *));
static void historyRows(void *context, const char *json) {
  QStringList rows;
  for (auto item : QJsonDocument::fromJson(json).array())
    rows.append(item.toString());
  static_cast<QStringListModel *>(context)->setStringList(rows);
}
static void pendingCacheClear() {
  if (profile->isOffTheRecord() || testMode)
    return;
  QSettings settings(prefFile(), QSettings::IniFormat);
  if (!settings.value("privacy/clearCacheNextStart", false).toBool())
    return;
  QDir().mkpath(QFileInfo(daily::sessionFile()).absolutePath());
  QLockFile lock(daily::sessionFile() + ".lock");
  lock.setStaleLockTime(0);
  if (!lock.tryLock())
    return;
  QEventLoop loop;
  bool completed = false;
  QObject::connect(profile, &QWebEngineProfile::clearHttpCacheCompleted, &loop,
                   [&] {
                     completed = true;
                     loop.quit();
                   });
  QTimer::singleShot(15000, &loop, &QEventLoop::quit);
  profile->clearHttpCache();
  if (!completed)
    loop.exec();
  if (completed) {
    settings.remove("privacy/clearCacheNextStart");
    settings.sync();
  } else
    qWarning() << "Cache clearing not confirmed; will retry next launch";
}
static void clearData(const QString &data) {
  if (profile->isOffTheRecord())
    return;
  QDialog d(win);
  d.setWindowTitle("Clear browsing data");
  d.resize(qMin(win->width(), 475), 360);
  QVBoxLayout layout(&d);
  layout.setContentsMargins(22, 18, 22, 18);
  layout.setSpacing(12);
  auto label = [&](QString text) {
    auto w = new QLabel(text);
    w->setWordWrap(true);
    w->setTextFormat(Qt::PlainText);
    layout.addWidget(w);
    return w;
  };
  label("All time · This Vela profile")
      ->setStyleSheet("font-size:17px;font-weight:600");
  const auto rows = QJsonDocument::fromJson(data.toUtf8()).array();
  auto option = [&](QString name) {
    auto w = new QCheckBox(name);
    w->setAccessibleName(name);
    layout.addWidget(w);
    return w;
  };
  auto history = option("Browsing history");
  history->setEnabled(!rows.isEmpty());
  auto cookies = option("Cookies");
  auto cache = option("Cached images and files");
  cache->setEnabled(!QSettings(prefFile(), QSettings::IniFormat)
                         .value("privacy/clearCacheNextStart", false)
                         .toBool());
  label(cache->isEnabled()
            ? "Cache will be cleared on the next launch after all Vela windows "
              "close."
            : "Cache clearing is scheduled for the next launch.");
  auto warning = label("Deleting cookies may sign you out. Open sites can set "
                       "new cookies. Local storage, saved sessions, bookmarks "
                       "and passwords are not removed.");
  auto status =
      label(cache->isEnabled() ? "Select what to clear. This cannot be undone."
                               : "Select other data to clear now.");
  layout.addStretch();
  auto actions = new QHBoxLayout;
  layout.addLayout(actions);
  actions->addStretch();
  auto cancel = new FacetButton("Cancel");
  cancel->setDefault(true);
  actions->addWidget(cancel);
  auto apply = new FacetButton("Clear selected");
  apply->setAutoDefault(false);
  apply->setEnabled(false);
  actions->addWidget(apply);
  QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
  for (auto w : {history, cookies, cache})
    QObject::connect(w, &QCheckBox::toggled, &d, [=] {
      apply->setEnabled(history->isChecked() || cookies->isChecked() ||
                        cache->isChecked());
    });
  QObject::connect(
      apply, &QPushButton::clicked, &d,
      [&, history, cookies, cache, apply, cancel, status, warning] {
        QStringList summary;
        if (history->isChecked()) {
          QStringListModel remaining;
          if (!history_remove(QJsonDocument(rows)
                                  .toJson(QJsonDocument::Compact)
                                  .constData(),
                              &remaining, historyRows)) {
            status->setText(
                "Could not save history. Nothing was cleared. Try again.");
            return;
          }
          QList<QUrl> urls;
          for (auto item : rows)
            urls.append(QUrl(item.toString()));
          profile->clearVisitedLinks(urls);
          summary << "History entries removed.";
        }
        if (cookies->isChecked()) {
          profile->cookieStore()->deleteAllCookies();
          summary << "Cookie deletion requested.";
        }
        for (auto w : {history, cookies, cache})
          w->setEnabled(false);
        apply->hide();
        warning->setText(summary.join(" "));
        warning->setVisible(!summary.isEmpty());
        cancel->setText("Done");
        cancel->setFocus();
        if (!cache->isChecked()) {
          status->hide();
          return;
        }
        QSettings settings(prefFile(), QSettings::IniFormat);
        settings.setValue("privacy/clearCacheNextStart", true);
        settings.sync();
        status->setText(settings.status() == QSettings::NoError
                            ? "Cache clearing scheduled"
                            : "Could not schedule cache clearing");
      });
  d.exec();
}
static void showHistory(const QString &data, bool clearPrompt) {
  if (clearPrompt) {
    clearData(data);
    return;
  }
  if (profile->isOffTheRecord())
    return;
  QDialog d(win);
  d.setWindowTitle("History");
  d.resize(qMin(win->width(), 740), 480);
  QVBoxLayout layout(&d);
  layout.setContentsMargins(16, 16, 16, 16);
  layout.setSpacing(10);
  QLineEdit query;
  query.setAccessibleName("Search history");
  query.setPlaceholderText("Search history");
  query.setClearButtonEnabled(true);
  layout.addWidget(&query);
  QStringListModel source;
  historyRows(&source, data.toUtf8().constData());
  QSortFilterProxyModel filter;
  filter.setSourceModel(&source);
  filter.setFilterCaseSensitivity(Qt::CaseInsensitive);
  QListView list;
  list.setAccessibleName("Visited addresses");
  list.setUniformItemSizes(true);
  list.setModel(&filter);
  list.setEditTriggers(QAbstractItemView::NoEditTriggers);
  list.setSelectionMode(QAbstractItemView::ExtendedSelection);
  list.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  list.setTextElideMode(Qt::ElideMiddle);
  list.setStyleSheet(
      "QListView{border:none} QListView::item{padding:9px} "
      "QListView::item:selected{background:#44352e;color:#ffae84}");
  layout.addWidget(&list, 1);
  QLabel count;
  layout.addWidget(&count);
  QHBoxLayout actions;
  layout.addLayout(&actions);
  FacetButton remove("Remove selected"), clear("Clear history"), done("Done");
  for (auto b : {&remove, &clear, &done}) {
    b->setAutoDefault(false);
    b->setAccessibleName(b->text());
    actions.addWidget(b);
  }
  auto update = [&] {
    count.setText(
        source.rowCount()
            ? source.rowCount() == 1
                  ? (filter.rowCount() ? "1 address" : "No matching addresses")
                  : QString("%1 of %2 addresses")
                        .arg(filter.rowCount())
                        .arg(source.rowCount())
            : "History is empty");
    clear.setEnabled(source.rowCount() > 0);
    remove.setEnabled(list.selectionModel()->hasSelection());
  };
  QObject::connect(&query, &QLineEdit::textChanged, &d, [&](QString text) {
    list.clearSelection();
    filter.setFilterFixedString(text);
    list.setCurrentIndex(filter.index(0, 0));
    update();
  });
  QObject::connect(list.selectionModel(),
                   &QItemSelectionModel::selectionChanged, &d, update);
  auto open = [&](QModelIndex index) {
    if (index.isValid()) {
      auto url = index.data().toString();
      d.accept();
      post(8, 0, url);
    }
  };
  QObject::connect(&list, &QListView::activated, &d, open);
  QObject::connect(&query, &QLineEdit::returnPressed, &d,
                   [&] { open(filter.index(0, 0)); });
  auto confirm = [&](bool all) {
    QJsonArray rows;
    if (all)
      rows = QJsonArray::fromStringList(source.stringList());
    else
      for (auto idx : list.selectionModel()->selectedRows())
        rows.append(idx.data().toString());
    if (rows.isEmpty())
      return;
    QMessageBox box(
        QMessageBox::Question, "History",
        rows.size() == 1 ? QString("Remove this address from browsing history?")
        : all ? QString("Clear all %1 addresses from browsing history?")
                    .arg(rows.size())
              : QString("Remove %1 selected addresses from history?")
                    .arg(rows.size()),
        QMessageBox::Cancel, &d);
    box.setInformativeText("This cannot be undone. Bookmarks, open tabs, saved "
                           "sessions, backups and site data are not affected.");
    auto yes = box.addButton(all ? "Clear all" : "Remove",
                             QMessageBox::DestructiveRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.setEscapeButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != yes)
      return;
    if (!history_remove(
            QJsonDocument(rows).toJson(QJsonDocument::Compact).constData(),
            &source, historyRows)) {
      QMessageBox::warning(
          &d, "History",
          "Could not save your changes. Reopen History and try again.");
      return;
    }
    QList<QUrl> urls;
    for (auto item : rows)
      urls.append(QUrl(item.toString()));
    profile->clearVisitedLinks(urls);
    list.clearSelection();
    update();
  };
  QObject::connect(&remove, &QPushButton::clicked, &d, [&] { confirm(false); });
  QObject::connect(&clear, &QPushButton::clicked, &d, [&] { confirm(true); });
  QObject::connect(&done, &QPushButton::clicked, &d, &QDialog::accept);
  QShortcut del(QKeySequence::Delete, &list);
  del.setContext(Qt::WidgetShortcut);
  QObject::connect(&del, &QShortcut::activated, &d, [&] { confirm(false); });
  update();
  query.setFocus();

  d.exec();
}