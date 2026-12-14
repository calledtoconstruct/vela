#pragma once
namespace siteZoom {
static QHash<QString, int> levels;
static QSet<QWebEngineView *> pages;
static int standard() { return qBound(30, number("zoom", 100), 400); }
static QString key(QUrl u) {
  if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() ||
      (u.scheme() != "https" && u.scheme() != "http"))
    return {};
  u.setQuery(QString());
  u.setFragment(QString());
  u.setPath(QString());
  if (u.port() == (u.scheme() == "https" ? 443 : 80))
    u.setPort(-1);
  return QString::fromLatin1(
      QCryptographicHash::hash(u.toEncoded(), QCryptographicHash::Sha256)
          .toHex());
}
static void load() {
  levels.clear();
  if (profile->isOffTheRecord() || testMode)
    return;
  QSettings file(prefFile(), QSettings::IniFormat);
  file.beginGroup("siteZoom");
  for (auto k : file.childKeys()) {
    int level = file.value(k).toInt();
    if (k.size() == 64 && level >= 30 && level <= 400)
      levels.insert(k, level);
  }
}
static int percent(const QUrl &u) { return levels.value(key(u), standard()); }
static void apply(QWebEngineView *v) {
  int target = percent(v->url());
  if (qRound(v->zoomFactor() * 100) != target)
    v->setZoomFactor(target / 100.);
}
static void refresh() {
  for (auto v : pages)
    apply(v);
}
static void watch(QWebEngineView *v) {
  pages.insert(v);
  QObject::connect(v, &QObject::destroyed, [v] { pages.remove(v); });
  QObject::connect(v, &QWebEngineView::urlChanged, v, [v] { apply(v); });
  QObject::connect(v, &QWebEngineView::loadFinished, v, [v](bool ok) {
    if (ok)
      apply(v);
  });
  apply(v);
}
static void persist(const QString &k) {
  if (profile->isOffTheRecord() || testMode)
    return;
  QSettings file(prefFile(), QSettings::IniFormat);
  file.beginGroup("siteZoom");
  if (levels.contains(k))
    file.setValue(k, levels.value(k));
  else
    file.remove(k);
  file.sync();
  if (file.status() != QSettings::NoError)
    win->statusBar()->showMessage("Could not save page zoom", 5000);
}
static void change(int direction) {
  auto v = view();
  if (!v)
    return;
  auto k = key(v->url());
  int target = standard();
  int current = qRound(v->zoomFactor() * 100);
  constexpr int steps[] = {30,  40,  50,  67,  75,  80,  90,  100,
                           110, 125, 150, 175, 200, 250, 300, 400};
  if (direction > 0) {
    target = 400;
    for (auto step : steps)
      if (step > current) {
        target = step;
        break;
      }
  }
  if (direction < 0) {
    target = 30;
    for (auto step : steps)
      if (step < current)
        target = step;
  }
  win->statusBar()->showMessage(QString("Page zoom: %1%").arg(target), 1800);
  if (k.isEmpty()) {
    v->setZoomFactor(target / 100.);
    return;
  }
  if (target == standard())
    levels.remove(k);
  else
    levels.insert(k, target);
  persist(k);
  for (auto page : pages)
    if (key(page->url()) == k)
      apply(page);
}
static void clear() {
  levels.clear();
  persist(QString());
  refresh();
}
} // namespace siteZoom
