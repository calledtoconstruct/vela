#pragma once
#include <QNetworkCookie>
#include <QWebEngineCookieStore>
#include <set>
namespace siteStorage {
using Key = std::tuple<QString, QByteArray, QString>;
static Key key(const QNetworkCookie &c) {
  return {c.domain(), c.name(), c.path()};
}
// Chromium may emit the initial list only once. Keep metadata, never values.
struct CookieIndex {
  QMap<Key, QNetworkCookie> live;
  QMap<Key, qint64> removed;
};
extern "C" bool cookie_metadata(const char *, const char *, void *,
                                void (*)(void *, const char *));
static void receiveRows(void *ctx, const char *data) {
  auto &out = *static_cast<QList<QNetworkCookie> *>(ctx);
  for (auto row : QJsonDocument::fromJson(data).array()) {
    auto a = row.toArray();
    QNetworkCookie c(a.at(1).toString().toLatin1(), {});
    c.setDomain(a.at(0).toString());
    c.setPath(a.at(2).toString());
    c.setSecure(a.at(3).toBool());
    c.setHttpOnly(a.at(4).toBool());
    out.append(c);
  }
}

static auto watchCookies(QWebEngineProfile *p) {
  auto index = std::make_shared<CookieIndex>();
  auto store = p->cookieStore();
  QObject::connect(store, &QWebEngineCookieStore::cookieAdded, p,
                   [index](QNetworkCookie c) {
                     c.setValue({});
                     index->removed.remove(key(c));
                     index->live.insert(key(c), c);
                   });
  QObject::connect(store, &QWebEngineCookieStore::cookieRemoved, p,
                   [index](const QNetworkCookie &c) {
                     index->live.remove(key(c));
                     index->removed.insert(key(c),
                                           QDateTime::currentSecsSinceEpoch());
                   });
  // Suppress stale disk rows only until Chromium flushes its write batch.
  auto expiry = new QTimer(p);
  expiry->setTimerType(Qt::VeryCoarseTimer);
  QObject::connect(expiry, &QTimer::timeout, p, [index] {
    auto cutoff = QDateTime::currentSecsSinceEpoch() - 60;
    index->removed.removeIf([cutoff](auto it) { return it.value() < cutoff; });
  });
  expiry->start(60000);
  store->loadAllCookies();
  return index;
}
static void manageCookies(const CookieIndex &index, QWebEngineView *v,
                          const QString &site) {
  if (profile->isOffTheRecord() || !v || view() != v || site.isEmpty() ||
      origin(v) != site)
    return;
  auto store = v->page()->profile()->cookieStore();
  const auto host = QUrl(site).host(QUrl::EncodeUnicode);
  QDialog box(win);
  box.setWindowTitle("Site cookies");
  box.resize(qMin(win->width() - 24, 480), 420);
  QVBoxLayout layout(&box);
  layout.setContentsMargins(18, 16, 18, 16);
  layout.setSpacing(10);
  auto label = [&](QString text) {
    auto l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    layout.addWidget(l);
    return l;
  };
  label(host)->setStyleSheet("font-weight:600;font-size:16px");
  label("All ports on this host. Domain cookies also affect subdomains. "
        "Removing cookies may sign you out.");
  auto scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  auto panel = new QWidget;
  auto rows = new QVBoxLayout(panel);
  rows->setAlignment(Qt::AlignTop);
  scroll->setWidget(panel);
  layout.addWidget(scroll, 1);
  auto status = label("Loading cookies…");
  auto row = new QHBoxLayout;
  layout.addLayout(row);
  row->addStretch();
  auto cancel = new FacetButton("Cancel");
  cancel->setDefault(true);
  row->addWidget(cancel);
  auto remove = new FacetButton("Remove selected");
  remove->setEnabled(false);
  remove->setAutoDefault(false);
  row->addWidget(remove);

  struct Entry {
    QNetworkCookie cookie;
    QCheckBox *check = nullptr;
  };
  QMap<Key, Entry> entries;
  std::set<Key> pending;
  int requested = 0;

  auto matches = [&](const QNetworkCookie &c) {
    auto domain = c.domain().toLower();
    if (domain.startsWith('.'))
      domain.remove(0, 1);
    return !domain.isEmpty() && domain == host;
  };
  QList<QNetworkCookie> saved;
  auto file = profile->persistentStoragePath() + "/Cookies";
  bool complete =
      !QFileInfo::exists(file) ||
      cookie_metadata(file.toUtf8(), host.toUtf8(), &saved, receiveRows);
  if (!complete)
    label("Saved cookies unavailable. Showing live changes only.");
  auto update = [&] {
    if (requested)
      return;
    bool selected = false;
    for (auto &entry : entries)
      selected |= entry.check->isChecked();
    remove->setEnabled(selected);
    status->setText(entries.isEmpty()
                        ? "No cookies found for this host."
                        : "Select cookies to remove. Values are hidden.");
  };
  QTimer::singleShot(750, &box, update);
  auto add = [&](QNetworkCookie c) {
    c.setValue({});
    if (requested || !matches(c))
      return;
    auto &e = entries[key(c)];
    if (!e.check) {
      e.check = new QCheckBox;
      rows->addWidget(e.check);
      QObject::connect(e.check, &QCheckBox::toggled, &box, update);
    }
    e.cookie = c;
    QString text = QString::fromLatin1(c.name()) + " · " + c.path();
    if (c.isHttpOnly())
      text += " · HttpOnly";
    if (c.isSecure())
      text += " · Secure";
    if (c.domain().startsWith('.'))
      text += " · Domain";
    e.check->setText(QString(text).replace("&", "&&"));
    e.check->setAccessibleName(text);
    e.check->setToolTip(Qt::convertFromPlainText(text));
    update();
  };
  for (const auto &c : saved)
    if (!index.removed.count(key(c)) && !index.live.contains(key(c)))
      add(c);
  for (const auto &c : index.live)
    add(c);
  QObject::connect(store, &QWebEngineCookieStore::cookieAdded, &box, add);
  QObject::connect(store, &QWebEngineCookieStore::cookieRemoved, &box,
                   [&](const QNetworkCookie &c) {
                     if (!matches(c))
                       return;
                     auto k = key(c);
                     if (!requested) {
                       auto it = entries.find(k);
                       if (it != entries.end()) {
                         it->check->hide();
                         it->check->deleteLater();
                         entries.erase(it);
                         update();
                       }
                       return;
                     }
                     if (!pending.erase(k))
                       return;
                     entries[k].check->hide();
                     if (pending.empty()) {
                       status->setText(
                           requested == 1
                               ? "Removed 1 cookie"
                               : QString("Removed %1 cookies").arg(requested));
                       cancel->setText("Done");
                       cancel->setFocus();
                     }
                   });
  QObject::connect(remove, &QPushButton::clicked, &box, [&] {
    if (view() != v || origin(v) != site) {
      box.reject();
      return;
    }
    for (auto it = entries.begin(); it != entries.end(); ++it) {
      if (it->check->isChecked())
        pending.insert(it.key());
      it->check->setEnabled(false);
    }
    requested = pending.size();
    remove->hide();
    cancel->setText("Close");
    status->setText("Removing cookies…");
    QTimer::singleShot(5000, &box, [&] {
      if (!pending.empty())
        status->setText("Could not confirm all removals. Check again.");
    });
    const auto selected = pending;
    // Qt deleteCookie can match multiple paths by URL and name. Expire
    // exactly this host/domain + path + name through Chromium instead.
    for (const auto &k : selected) {
      auto c = entries[k].cookie;
      if (c.name().isEmpty() || c.name().contains(';') ||
          c.name().contains('=') || !c.path().startsWith('/') ||
          c.path().contains(';'))
        continue;
      if (!c.domain().startsWith('.'))
        c.setDomain({});
      c.setExpirationDate(QDateTime::fromSecsSinceEpoch(1, QTimeZone::UTC));
      store->setCookie(c, QUrl(site));
    }
  });
  QObject::connect(cancel, &QPushButton::clicked, &box, &QDialog::reject);
  QObject::connect(v, &QWebEngineView::loadStarted, &box, &QDialog::reject);
  QObject::connect(v, &QObject::destroyed, &box, &QDialog::reject);
  QObject::connect(tabs, &QTabWidget::currentChanged, &box, &QDialog::reject);
  store->loadAllCookies();
  box.exec();
}
} // namespace siteStorage