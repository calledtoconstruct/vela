#pragma once
#include "network_privacy.hpp"
#include <QWebEngineCookieStore>
#include <QWebEngineUrlRequestInfo>
#include <QWebEngineUrlRequestInterceptor>
#include <atomic>
extern "C" int network_block(const char *, const char *, const char *,
                             const char *);
extern "C" bool network_rules_ready();
class Protection final : public QWebEngineUrlRequestInterceptor {
public:
  using QWebEngineUrlRequestInterceptor::QWebEngineUrlRequestInterceptor;
  std::atomic<bool> enabled{true};
  std::atomic<int> hits{0};
  static bool matches(QString name) {
    static const QSet<QString> domains = {"doubleclick.net",
                                          "googlesyndication.com",
                                          "googleadservices.com",
                                          "googletagservices.com",
                                          "adservice.google.com",
                                          "amazon-adsystem.com",
                                          "adnxs.com",
                                          "adsrvr.org",
                                          "scorecardresearch.com",
                                          "quantserve.com",
                                          "pubmatic.com",
                                          "criteo.com",
                                          "criteo.net",
                                          "rubiconproject.com",
                                          "openx.net",
                                          "taboola.com",
                                          "outbrain.com",
                                          "ads.yahoo.com",
                                          "ads.linkedin.com",
                                          "google-analytics.com",
                                          "analytics.google.com",
                                          "pixel.facebook.com",
                                          "connect.facebook.net",
                                          "hotjar.com",
                                          "clarity.ms",
                                          "bat.bing.com",
                                          "analytics.tiktok.com",
                                          "analytics.twitter.com",
                                          "pixel.wp.com",
                                          "cdn.segment.com",
                                          "api.segment.io",
                                          "api.mixpanel.com",
                                          "api.amplitude.com",
                                          "snap.licdn.com",
                                          "static.ads-twitter.com"};
    name = name.toLower();
    while (name.endsWith('.'))
      name.chop(1);
    while (name.contains('.')) {
      if (domains.contains(name))
        return true;
      name.remove(0, name.indexOf('.') + 1);
    }
    return false;
  }
  static QString origin(QUrl url) {
    if (!daily::webPage(url))
      return {};
    url.setPath({});
    url.setQuery(QString());
    url.setFragment(QString());
    if (url.port() == (url.scheme() == "https" ? 443 : 80))
      url.setPort(-1);
    return url.toString(QUrl::FullyEncoded);
  }
  QReadWriteLock mutex;
  QSet<QString> exceptions;
  QHash<QString, int> counts;
  bool paused(const QString &site) {
    QReadLocker read(&mutex);
    return exceptions.contains(site);
  }
  void toggle(const QString &site) {
    if (site.isEmpty())
      return;
    QWriteLocker write(&mutex);
    if (!exceptions.remove(site))
      exceptions.insert(site);
  }
  int count(const QString &site) {
    QReadLocker read(&mutex);
    return counts.value(site);
  }
  static const char *type(QWebEngineUrlRequestInfo::ResourceType t) {
    using R = QWebEngineUrlRequestInfo;
    switch (t) {
    case R::ResourceTypeImage:
    case R::ResourceTypeFavicon:
      return "image";
    case R::ResourceTypeScript:
    case R::ResourceTypeWorker:
    case R::ResourceTypeSharedWorker:
    case R::ResourceTypeServiceWorker:
      return "script";
    case R::ResourceTypeSubFrame:
      return "subdocument";
    case R::ResourceTypeStylesheet:
      return "stylesheet";
    case R::ResourceTypeFontResource:
      return "font";
    case R::ResourceTypeObject:
      return "object";
    case R::ResourceTypeMedia:
      return "media";
    case R::ResourceTypeXhr:
      return "xmlhttprequest";
    case R::ResourceTypePing:
      return "ping";
    default:
      return "other";
    }
  }
  void interceptRequest(QWebEngineUrlRequestInfo &info) override {
    using R = QWebEngineUrlRequestInfo;
    const auto t = info.resourceType();
    if (privacy::gpc && (info.requestUrl().scheme() == "https" ||
                         info.requestUrl().scheme() == "http"))
      info.setHttpHeader("Sec-GPC", "1");
    if (!enabled || t == R::ResourceTypeMainFrame ||
        t == R::ResourceTypeNavigationPreloadMainFrame)
      return;
    auto u = info.requestUrl();
    if (u.scheme() != "https" && u.scheme() != "http")
      return;
    auto first = info.firstPartyUrl();
    auto site = origin(first);
    if (!site.isEmpty() && paused(site))
      return;
    auto src = info.initiator();
    if (!daily::webPage(src))
      src = first;
    auto decision = network_block(
        u.toEncoded(QUrl::RemoveUserInfo | QUrl::RemoveFragment).constData(),
        src.toEncoded(QUrl::RemoveUserInfo | QUrl::RemoveFragment).constData(),
        type(t), info.requestMethod().constData());
    bool crossPing = t == R::ResourceTypePing && daily::webPage(first) &&
                     first.host() != u.host();
    if (crossPing || decision == 1 || (decision < 0 && matches(u.host()))) {
      info.block(true);
      ++hits;
      if (!site.isEmpty()) {
        QWriteLocker write(&mutex);
        if (counts.size() >= 1024 && !counts.contains(site))
          counts.erase(counts.begin());
        ++counts[site];
      }
    }
  }
};
static Protection *guard = nullptr;
#include "cosmetic.hpp"
static void protectionPanel() {
  QPointer<QWebEngineView> page = view();
  auto site = page ? Protection::origin(page->url()) : QString();
  QDialog d(win);
  d.setWindowTitle("Site protection");
  d.resize(460, 245);
  QVBoxLayout layout(&d);
  layout.setContentsMargins(18, 16, 18, 16);
  layout.setSpacing(12);
  auto text = [&](QString s) {
    auto label = new QLabel;
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setText(s);
    layout.addWidget(label);
    return label;
  };
  auto title = text(site.isEmpty() ? "Protection" : site);
  title->setStyleSheet("font:18px 'Adwaita Sans';color:#eef2f6");
  bool off = guard->paused(site);
  text(!guard->enabled ? "Filtering is off globally."
       : off           ? "Filtering paused for this site."
       : network_rules_ready()
           ? "Network and element filtering on · EasyList + EasyPrivacy"
           : "Limited protection · fallback domain list");
  if (!site.isEmpty())
    text(QString("Blocked on this site: %1").arg(guard->count(site)));
  text(QString("Blocked in this window: %1").arg(guard->hits.load()));
  text("Cross-host beacons follow the ad and tracker setting. Local rules · "
       "December 2026. Pausing applies to this exact origin "
       "until you close Vela. Cookie settings are separate.");
  auto actions = new QHBoxLayout;
  layout.addLayout(actions);
  auto change =
      new FacetButton(off ? "Resume on this site" : "Pause on this site");
  auto done = new FacetButton("Done");
  actions->addWidget(change);
  actions->addWidget(done);
  change->setEnabled(!site.isEmpty() && guard->enabled);
  QObject::connect(done, &QPushButton::clicked, &d, &QDialog::accept);
  QObject::connect(change, &QPushButton::clicked, &d, [&] {
    if (page && page == view() && Protection::origin(page->url()) == site) {
      guard->toggle(site);
      page->reload();
    }
    d.accept();
  });
  if (page)
    QObject::connect(page, &QWebEngineView::urlChanged, &d, &QDialog::reject);
  d.exec();
}
static QSplitter *splitter;
static QWidget *mainPane;
static QWidget *navBar;
static QWidget *splitNav;
static void alignPanes() {
  if (!splitNav)
    return;
  int space =
      tabs->tabBar()->isVisible() && tabs->tabPosition() == QTabWidget::North
          ? tabs->tabBar()->height()
          : 0;
  if (marksBar && marksBar->isVisible())
    space += marksBar->height();
  splitNav->setFixedHeight((touchMode ? 0 : navBar->height()) + space);
  splitNav->layout()->setContentsMargins(5, 7, 5, 7 + space);
}
class PaneWatch : public QObject {
public:
  using QObject::QObject;
  bool eventFilter(QObject *, QEvent *e) override {
    if (e->type() == QEvent::Show || e->type() == QEvent::Hide ||
        e->type() == QEvent::Resize)
      QTimer::singleShot(0, this, alignPanes);
    return false;
  }
};
static QTreeWidget *rail;
static QWidget *sidebar;
static QWidget *sidePage = nullptr;
static QPointer<QWebEngineView> secondary;
static int indexById(int key) {
  for (int i = 0; i < tabs->count(); i++)
    if (tabs->widget(i)->property("id").toInt() == key)
      return i;
  return -1;
}
static void refreshRail() {
  if (!rail || !sidebar->isVisible())
    return;
  QSignalBlocker lock(rail);
  QSet<QString> folded;
  for (int j = 0; j < rail->topLevelItemCount(); j++) {
    auto r = rail->topLevelItem(j);
    if (!r->isExpanded())
      folded.insert(r->text(0));
  }
  rail->clear();
  QMap<QString, QTreeWidgetItem *> groups;
  for (int j = 0; j < tabs->count(); j++) {
    auto w = tabs->widget(j);
    auto group = w->property("group").toString();
    if (group.isEmpty())
      group = "Ungrouped";
    if (!groups.contains(group)) {
      auto head = new QTreeWidgetItem(rail, {group});
      head->setFlags(Qt::ItemIsEnabled);
      head->setForeground(0, ember());
      head->setExpanded(!folded.contains(group));
      groups[group] = head;
    }
    auto row = new QTreeWidgetItem(groups[group],
                                   {tabs->tabText(j).replace("&&", "&")});
    if (w->property("pinned").toBool())
      row->setText(0, "Pinned · " + row->text(0));
    if (auto v = qobject_cast<QWebEngineView *>(w)) {
      if (v->page()->isAudioMuted())
        row->setText(0, "Muted · " + row->text(0));
      else if (v->page()->recentlyAudible())
        row->setText(0, "Playing · " + row->text(0));
    }
    row->setIcon(0, tabs->tabIcon(j));
    row->setData(0, Qt::UserRole, w->property("id"));
    row->setToolTip(0, tabUrl(j));
    if (w == tabs->currentWidget())
      rail->setCurrentItem(row);
  }
}
static void showRail(bool on) {
  sidebar->setVisible(on);
  tabs->tabBar()->setVisible(!on &&
                             (!number("single", 1) || tabs->count() > 1));
  if (on) {
    splitter->setSizes({qBound(128, win->width() / 6, 224),
                        qMax(250, win->width() * 4 / 5),
                        sidePage ? win->width() / 3 : 0});
    refreshRail();
  }
}
static void toggleRail() {
  auto on = sidebar->isHidden();
  prefs["vertical"] = on;
  syncLook(true);
  showRail(on);
}
static void groupCurrent() {
  auto page = QPointer<QWidget>(tabs->currentWidget());
  if (!page)
    return;
  QStringList names;
  for (int j = 0; j < tabs->count(); j++) {
    auto s = tabs->widget(j)->property("group").toString();
    if (!s.isEmpty() && !names.contains(s))
      names << s;
  }
  bool ok = false;
  auto name =
      QInputDialog::getItem(
          win, "Tab group",
          "Choose or type a group name. Leave blank to ungroup.", names,
          qMax(0, names.indexOf(page->property("group").toString())), true, &ok)
          .trimmed()
          .left(64);
  if (!ok || !page)
    return;
  page->setProperty("group", name);
  daily::changed();
  if (sidebar->isHidden())
    toggleRail();
  refreshRail();
}
static void closeSplit() {
  if (!sidePage)
    return;
  auto old = sidePage;
  splitNav = nullptr;
  sidePage = nullptr;
  secondary = nullptr;
  old->hide();
  old->deleteLater();
}
static void openSplit(QUrl url) {
  if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() ||
      (url.scheme() != "https" && url.scheme() != "http"))
    return;
  if (secondary) {
    secondary->load(url);
    return;
  }
  sidePage = new QWidget;
  sidePage->setAccessibleName("Split view");
  auto col = new QVBoxLayout(sidePage);
  col->setContentsMargins(0, 0, 0, 0);
  col->setSpacing(0);
  splitNav = new QWidget;
  splitNav->setObjectName("splitNav");
  auto nav = new QHBoxLayout(splitNav);
  nav->setSpacing(2);
  col->addWidget(splitNav);
  alignPanes();
  auto v = new QWebEngineView(profile, sidePage);
  watchStyles(v);
  secondary = v;
  siteZoom::watch(v);
  v->setAccessibleName("Secondary web content");
  auto input = new Field;
  input->setAccessibleName("Split address");
  input->setObjectName("address-bar");
  input->setMinimumWidth(54);
  auto tool = [&](QString glyph, QString name, auto fn) {
    auto t = new Tool(glyph);
    t->setAccessibleName(name);
    t->setToolTip(name);
    nav->addWidget(t);
    QObject::connect(t, &QPushButton::clicked, v, fn);
  };
  tool("back", "Split back", [v] { v->back(); });
  nav->addWidget(input, 1);
  tool("reload", "Split reload", [v] { v->reload(); });
  tool("close", "Close split view", closeSplit);
  col->addWidget(v);
  QObject::connect(v, &QWebEngineView::urlChanged, input, [input](QUrl u) {
    input->setText(u.toString());
    input->setCursorPosition(0);
  });
  QObject::connect(input, &QLineEdit::returnPressed, v, [input, v] {
    auto u = QUrl::fromUserInput(input->text());
    if ((u.scheme() == "https" || u.scheme() == "http") &&
        !u.host().isEmpty() && u.userInfo().isEmpty())
      v->load(u);
    else
      input->setText(v->url().toString());
  });
  splitter->addWidget(sidePage);
  int left = sidebar->isVisible() ? sidebar->width() : 0;
  int half = (win->width() - left) / 2;
  splitter->setSizes({left, half, half});
  v->load(url);
}
static void toggleSplit() {
  if (sidePage) {
    closeSplit();
    return;
  }
  QUrl url;
  for (int j = 0; j < tabs->count(); j++)
    if (j != tabs->currentIndex() && !tabUrl(j).isEmpty()) {
      url = QUrl(tabUrl(j));
      break;
    }
  if (!url.isValid() || url.isEmpty()) {
    if (view())
      url = view()->url();
    else
      url = QUrl::fromUserInput(
          QInputDialog::getText(win, "Split view", "Web address"));
  }
  openSplit(url);
}
static QString spacesPath() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         "/spaces.json";
}
static QJsonObject spaces() {
  QFile file(spacesPath());
  if (!file.open(QIODevice::ReadOnly))
    return {};
  return QJsonDocument::fromJson(file.readAll()).object();
}
static bool saveSpace(QString title) {
  if (profile->isOffTheRecord() || title.trimmed().isEmpty())
    return false;
  QJsonArray pages;
  for (int j = 0; j < tabs->count(); j++) {
    if (engineTab::isEngineTab(tabs->widget(j)))
      continue;
    auto u = QUrl(tabUrl(j));
    if ((u.scheme() == "http" || u.scheme() == "https") &&
        !u.host().isEmpty() && u.userInfo().isEmpty())
      pages.append(QJsonObject{
          {"url", u.toString()},
          {"pinned", tabs->widget(j)->property("pinned").toBool()},
          {"group", tabs->widget(j)->property("group").toString()}});
  }
  if (pages.isEmpty())
    return false;
  auto all = spaces();
  if (QFile::exists(spacesPath()) && all.isEmpty())
    return false;
  all[title] = pages;
  QDir().mkpath(QFileInfo(spacesPath()).absolutePath());
  QSaveFile file(spacesPath());
  if (!file.open(QIODevice::WriteOnly) ||
      !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner))
    return false;
  auto data = QJsonDocument(all).toJson();
  return file.write(data) == data.size() && file.commit();
}
static void manageSpaces() {
  if (profile->isOffTheRecord())
    return;
  QDialog d(win);
  d.setWindowTitle("Workspaces");
  d.resize(460, 360);
  QVBoxLayout col(&d);
  QListWidget list;
  QLineEdit name;
  name.setPlaceholderText("Workspace name");
  name.setMaxLength(80);
  auto all = spaces();
  list.addItems(all.keys());
  col.addWidget(&list);
  col.addWidget(&name);
  QPushButton save("Save open pages"), restore("Open in new tabs");
  col.addWidget(&save);
  col.addWidget(&restore);
  QObject::connect(&save, &QPushButton::clicked, &d, [&] {
    auto t = name.text().trimmed();
    if (all.contains(t) &&
        QMessageBox::question(&d, "Workspaces", "Replace this saved workspace?",
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes)
      return;
    if (!saveSpace(t)) {
      QMessageBox::warning(&d, "Workspaces",
                           "Enter a name and open a web page. Check write "
                           "access if this persists.");
      return;
    }
    d.accept();
  });
  QObject::connect(&restore, &QPushButton::clicked, &d, [&] {
    if (!list.currentItem())
      return;
    auto pages = all[list.currentItem()->text()].toArray();
    if (pages.size() > 12 &&
        QMessageBox::question(&d, "Workspaces",
                              QString("Open %1 pages?").arg(pages.size()),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes)
      return;
    d.accept();
    for (auto p : pages) {
      auto obj = p.toObject();
      QTimer::singleShot(0, win, [obj] {
        int before = tabs->count();
        event(8, 0, obj["url"].toString().toUtf8());
        if (tabs->count() > before) {
          setPinned(tabs->currentWidget(), obj["pinned"].toBool());
          tabs->currentWidget()->setProperty("group",
                                             obj["group"].toString().left(64));
        }
        refreshRail();
      });
    }
  });
  d.exec();
}
static void initLibrary() {
  sidebar = new QWidget;
  sidebar->setObjectName("sidebar");
  sidebar->setMinimumWidth(118);
  sidebar->setMaximumWidth(360);
  auto layout = new QVBoxLayout(sidebar);
  layout->setContentsMargins(6, 7, 6, 6);
  layout->setSpacing(6);
  rail = new QTreeWidget;
  rail->setAccessibleName("Vertical tabs");
  rail->setHeaderHidden(true);
  rail->setIndentation(10);
  rail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  rail->setTextElideMode(Qt::ElideRight);
  rail->setStyleSheet(
      "QTreeWidget{border:none;background:transparent;font:13px 'Adwaita "
      "Sans';color:#d8e2ee}QTreeWidget::item{padding:5px "
      "1px}QTreeWidget::item:selected{background:#293847;color:white}"
      "QTreeWidget::item:hover{background:#22303f}QScrollBar:vertical{"
      "background:transparent;width:4px}QScrollBar::handle:vertical{background:"
      "#4b6175}");
  auto buttons = new QHBoxLayout;
  buttons->setSpacing(0);
  layout->addLayout(buttons);
  layout->addWidget(rail, 1);
  auto button = [&](QString glyph, QString name, auto fn) {
    auto t = new Tool(glyph);
    t->setAccessibleName(name);
    t->setToolTip(name);
    buttons->addWidget(t);
    QObject::connect(t, &QPushButton::clicked, win, fn);
  };
  button("rail", "Horizontal tabs", toggleRail);
  buttons->addStretch();
  button("group", "Group current tab", groupCurrent);
  button("add", "New tab", [] { post(1, 0); });
  rail->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(rail, &QWidget::customContextMenuRequested, win,
                   [](QPoint pos) {
                     auto row = rail->itemAt(pos);
                     if (!row || !row->data(0, Qt::UserRole).isValid())
                       return;
                     int key = row->data(0, Qt::UserRole).toInt();
                     QMenu m(win);
                     int at = indexById(key);
                     if (at < 0)
                       return;
                     bool on = tabs->widget(at)->property("pinned").toBool();
                     auto pin = engineTab::isEngineTab(tabs->widget(at))
                                    ? nullptr
                                    : m.addAction(on ? "Unpin tab" : "Pin tab");
                     auto group = m.addAction("Move to group…");
                     auto close = m.addAction("Close tab");
                     auto choice = m.exec(rail->viewport()->mapToGlobal(pos));
                     int j = indexById(key);
                     if (j < 0)
                       return;
                     if (pin && choice == pin)
                       setPinned(tabs->widget(j), !on);
                     if (choice == close)
                       closeTabWidget(tabs->widget(j));
                     if (choice == group) {
                       tabs->setCurrentIndex(j);
                       groupCurrent();
                     }
                   });
  splitter->setHandleWidth(3);
  splitter->addWidget(sidebar);
  splitter->addWidget(mainPane);
  auto watch = new PaneWatch(win);
  navBar->installEventFilter(watch);
  if (marksBar)
    marksBar->installEventFilter(watch);
  tabs->tabBar()->installEventFilter(watch);
  splitter->setChildrenCollapsible(false);
  splitter->setStretchFactor(1, 1);
  sidebar->hide();
  QObject::connect(rail, &QTreeWidget::currentItemChanged, win,
                   [](QTreeWidgetItem *item) {
                     if (!item || !item->data(0, Qt::UserRole).isValid())
                       return;
                     int j = indexById(item->data(0, Qt::UserRole).toInt());
                     if (j >= 0)
                       tabs->setCurrentIndex(j);
                   });
  QObject::connect(tabs, &QTabWidget::currentChanged, win,
                   [] { QTimer::singleShot(0, win, refreshRail); });
}