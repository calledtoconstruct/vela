#pragma once
#include "tabs_api.hpp"
namespace addons {
using Info = QWebEngineExtensionInfo;
static QWebEngineExtensionManager *manager;
static QPointer<QDialog> panel;
static QPointer<QLabel> notice;
static QPointer<QListWidget> list;
static std::unique_ptr<QTemporaryDir> pending;
static QString sessionPath;
static QSet<QString> temporaryIds;
static QSet<QString> tabsReaders;
static void recordAccess(Info e, bool on);
static QJsonObject manifest(QString path) {
  QFile f(path + "/manifest.json");
  if (QFileInfo(f).isSymLink() || !QFileInfo(f).isFile() ||
      f.size() > 2097152 || !f.open(QIODevice::ReadOnly))
    return {};
  return QJsonDocument::fromJson(f.readAll()).object();
}
static QString review(const QJsonObject &m) {
  QStringList lines;
  if (m["permissions"].toArray().contains("tabs"))
    lines << "Tabs: this extension can read open page titles and URLs in this "
             "window.";
  if (m["permissions"].toArray().contains("nativeMessaging"))
    lines << "Native companion apps are not supported.";
  lines
      << "Vela supports a subset of browser APIs in popups and options pages.";
  for (auto key : {"permissions", "host_permissions", "optional_permissions",
                   "optional_host_permissions"})
    for (auto v : m[key].toArray())
      lines << QString(key) + ": " + v.toString();
  for (auto script : m["content_scripts"].toArray())
    for (auto match : script.toObject()["matches"].toArray())
      lines << "Page access: " + match.toString();
  lines.removeDuplicates();
  return lines.isEmpty() ? "No explicit permissions listed." : lines.join('\n');
}
static QString key(const Info &e) {
  return "addons/" + e.id() + "/" +
         QCryptographicHash::hash(QJsonDocument(manifest(e.path())).toJson(),
                                  QCryptographicHash::Sha256)
             .toHex();
}
static void notify(QString text) {
  if (notice)
    notice->setText(text);
  else
    win->statusBar()->showMessage(text, 6000);
}
static Info find(QString id) {
  for (auto e : manager->extensions())
    if (e.id() == id)
      return e;
  return {};
}
static void refresh() {
  if (!list)
    return;
  QString id = list->currentItem()
                   ? list->currentItem()->data(Qt::UserRole).toString()
                   : QString();
  list->clear();
  for (auto e : manager->extensions()) {
    if (!e.isInstalled() && !temporaryIds.contains(e.id()))
      continue;
    auto row = new QListWidgetItem(
        e.name() + "   ·   " + (e.isEnabled() ? "On" : "Off") + "   ·   " +
            (e.isInstalled() ? "Installed" : "Session"),
        list);
    row->setData(Qt::UserRole, e.id());
    if (id == e.id())
      list->setCurrentItem(row);
  }
  if (!list->currentItem() && list->count())
    list->setCurrentRow(0);
}
static void recordAccess(Info e, bool on) {
  tabsReaders.remove(e.id());
  if (on && manifest(e.path())["permissions"].toArray().contains("tabs"))
    tabsReaders.insert(e.id());
}
static void enable(Info e, bool on) {
  if (!e.isLoaded())
    return;
  recordAccess(e, on);
  manager->setExtensionEnabled(e, on);
  if (e.isInstalled()) {
    QSettings file(prefFile(), QSettings::IniFormat);
    file.setValue(key(e), on);
    file.sync();
    if (file.status() != QSettings::NoError)
      notify("Could not save this choice.");
  }
  refresh();
}
static void restore(Info e) {
  if (!e.isLoaded() || !e.isInstalled())
    return;
  QSettings file(prefFile(), QSettings::IniFormat);
  if (file.value(key(e), false).toBool()) {
    recordAccess(e, true);
    manager->setExtensionEnabled(e, true);
  }
}
static void init(QWebEngineExtensionManager *m) {
  manager = m;
  QObject::connect(m, &QWebEngineExtensionManager::loadFinished, win,
                   [](Info e) {
                     if (e.isInstalled())
                       restore(e);
                     else if (!sessionPath.isEmpty() &&
                              QFileInfo(e.path()) == QFileInfo(sessionPath)) {
                       sessionPath.clear();
                       if (e.isLoaded()) {
                         temporaryIds.insert(e.id());
                         enable(e, true);
                       }
                     }
                     if (!e.error().isEmpty()) {
                       sessionPath.clear();
                       notify(e.error());
                     }
                     refresh();
                   });
  QObject::connect(
      m, &QWebEngineExtensionManager::installFinished, win, [](Info e) {
        pending.reset();
        notify(e.isInstalled()
                   ? "Installed. Review permissions and enable when ready."
                   : "Installation failed: " + e.error());
        refresh();
      });
  auto removed = [](Info e) {
    if (e.error().isEmpty()) {
      QSettings file(prefFile(), QSettings::IniFormat);
      tabsReaders.remove(e.id());
      temporaryIds.remove(e.id());
      if (!e.id().isEmpty())
        file.remove("addons/" + e.id());
      notify("Extension removed from Vela.");
    } else
      notify(e.error());
    refresh();
  };
  QObject::connect(m, &QWebEngineExtensionManager::uninstallFinished, win,
                   removed);
  QObject::connect(m, &QWebEngineExtensionManager::unloadFinished, win,
                   removed);
  for (auto e : m->extensions())
    restore(e);
}
static bool stage(QString source) {
  if (pending || !QFileInfo(source).isDir() || QFileInfo(source).isSymLink())
    return false;
  auto root = QDir(QFileInfo(source).canonicalFilePath());
  if (root.isRoot() || manifest(root.path())["manifest_version"].toInt() != 3)
    return false;
  auto temp = std::make_unique<QTemporaryDir>();
  if (!temp->isValid() || temp->path().startsWith(root.path() + "/"))
    return false;
  QDirIterator it(root.path(),
                  QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden |
                      QDir::System,
                  QDirIterator::Subdirectories);
  qint64 size = 0;
  int count = 0;
  while (it.hasNext()) {
    it.next();
    auto file = it.fileInfo();
    auto rel = root.relativeFilePath(file.filePath());
    if (++count > 20000 || file.isSymLink() || rel.startsWith("../") ||
        rel.startsWith(".git/") || rel == ".git" || rel.endsWith(".pem") ||
        rel == ".env")
      return false;
    if (rel == "_metadata" || rel.startsWith("_metadata/"))
      continue;
    auto dest = temp->filePath(rel);
    if (file.isDir()) {
      if (!QDir().mkpath(dest))
        return false;
    } else if (!file.isFile() || (size += file.size()) > 268435456 ||
               !QFile::copy(file.filePath(), dest))
      return false;
  }
  if (manifest(temp->path())["manifest_version"].toInt() != 3)
    return false;
  pending = std::move(temp);
  return true;
}
static bool confirm(QWidget *owner, QString path, QString action) {
  auto m = manifest(path);
  QMessageBox box(owner);
  box.setWindowTitle("Extension permissions");
  box.setIcon(QMessageBox::Warning);
  box.setTextFormat(Qt::PlainText);
  box.setText(action + "\n" + m["name"].toString().left(100) + "   " +
              m["version"].toString());
  box.setInformativeText(
      "Only continue if you trust this code. It may read or change pages you "
      "visit. Vela does not verify store signatures or update local copies. "
      "Some browser APIs may not work.\n\n" +
      review(m).left(420));
  box.setDetailedText(review(m));
  box.setStandardButtons(QMessageBox::Yes | QMessageBox::Cancel);
  box.setDefaultButton(QMessageBox::Cancel);
  return box.exec() == QMessageBox::Yes;
}
static void install(QString src) {
  if (src.isEmpty())
    return;
  if (!stage(src)) {
    notify("Choose a self-contained Manifest V3 folder without links or "
           "private files. Only one installation at a time.");
    return;
  }
  if (!confirm(panel, pending->path(), "Install a local copy in Vela?")) {
    pending.reset();
    return;
  }
  notify("Installing…");
  manager->installExtension(pending->path());
}
static void session() {
  auto path = QFileDialog::getExistingDirectory(
      panel ? panel.data() : static_cast<QWidget *>(win),
      "Choose unpacked extension");
  if (path.isEmpty())
    return;
  if (manifest(path)["manifest_version"].toInt() != 3) {
    notify("Choose a folder containing a Manifest V3 extension.");
    return;
  }
  if (confirm(panel ? panel.data() : static_cast<QWidget *>(win), path,
              "Enable for this session only?")) {
    sessionPath = path;
    manager->loadExtension(path);
  }
}
static QStringList candidates(QString root) {
  QStringList results;
  auto dirs = QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks;
  for (auto profileName :
       QDir(root).entryList({"Default", "Profile *"}, dirs)) {
    auto path = root + "/" + profileName + "/Extensions";
    if (QFileInfo(path).isSymLink())
      continue;
    for (auto id : QDir(path).entryList(dirs)) {
      if (!QRegularExpression("^[a-p]{32}$").match(id).hasMatch())
        continue;
      QDir versions(path + "/" + id);
      QString best;
      QVersionNumber latest;
      for (auto version : versions.entryList(dirs)) {
        auto folder = versions.filePath(version);
        auto m = manifest(folder);
        auto n = QVersionNumber::fromString(m["version"].toString());
        if (m["manifest_version"].toInt() == 3 &&
            (best.isEmpty() || n > latest)) {
          best = folder;
          latest = n;
        }
      }
      if (!best.isEmpty())
        results << best;
    }
  }
  return results;
}
static void pick() {
  QDialog dlg(panel);
  dlg.setWindowTitle("Import extension");
  dlg.resize(620, 400);
  QVBoxLayout col(&dlg);
  col.addWidget(new QLabel("Choose one local copy. Browser data, logins and "
                           "settings stay in the source profile."));
  QListWidget entries;
  col.addWidget(&entries);
  for (QString source :
       {"BraveSoftware/Brave-Browser", "chromium", "google-chrome"}) {
    auto root = QStandardPaths::writableLocation(
                    QStandardPaths::GenericConfigLocation) +
                "/" + source;
    for (auto path : candidates(root)) {
      auto m = manifest(path);
      QString name = m["name"].toString();
      if (name.startsWith("__MSG_") && name.endsWith("__")) {
        auto token = name.mid(6, name.size() - 8);
        name = path.section('/', -2, -2);
        for (QString locale :
             QStringList{m["default_locale"].toString(), "en", "en_US"}) {
          if (!QRegularExpression("^[a-zA-Z_]{2,16}$").match(locale).hasMatch())
            continue;
          QFile f(path + "/_locales/" + locale + "/messages.json");
          if (QFileInfo(f).isSymLink() ||
              !QFileInfo(f).canonicalFilePath().startsWith(
                  QFileInfo(path).canonicalFilePath() + "/") ||
              f.size() > 2097152 || !f.open(QIODevice::ReadOnly))
            continue;
          auto label = QJsonDocument::fromJson(f.readAll())
                           .object()[token]
                           .toObject()["message"]
                           .toString();
          if (!label.isEmpty()) {
            name = label.left(100);
            break;
          }
        }
      }
      auto row = new QListWidgetItem(
          name + "   ·   " + m["version"].toString() + "   ·   " +
              source.section('/', -1) + " / " + path.section('/', -4, -4),
          &entries);
      row->setData(Qt::UserRole, path);
    }
  }
  QPushButton ok(entries.count() ? "Review permissions…"
                                 : "No Manifest V3 folders found");
  col.addWidget(&ok);
  ok.setEnabled(entries.count());
  entries.setCurrentRow(0);
  QObject::connect(&ok, &QPushButton::clicked, &dlg, &QDialog::accept);
  if (dlg.exec() && entries.currentItem())
    install(entries.currentItem()->data(Qt::UserRole).toString());
}
static QUrl optionsUrl(Info e) {
  if (!e.isEnabled() || e.id().isEmpty())
    return {};
  auto m = manifest(e.path());
  auto page =
      m["options_ui"].toObject()["page"].toString(m["options_page"].toString());
  QUrl relative(page, QUrl::StrictMode);
  if (page.isEmpty() || !relative.isValid() || !relative.isRelative() ||
      !relative.authority().isEmpty() || relative.path().isEmpty())
    return {};
  auto url = QUrl("chrome-extension://" + e.id() + "/").resolved(relative);
  return url.host() == e.id() && url.scheme() == "chrome-extension" ? url
                                                                    : QUrl();
}
static QWebEngineView *popup(Info e, bool options = false) {
  auto url = options ? optionsUrl(e) : e.actionPopupUrl();
  if (!e.isEnabled() || url.scheme() != "chrome-extension" ||
      url.host() != e.id())
    return nullptr;
  auto d = new QDialog(panel ? panel.data() : static_cast<QWidget *>(win));
  d->setAttribute(Qt::WA_DeleteOnClose);
  d->setWindowTitle(e.name());
  d->resize(options ? 760 : 430, options ? 610 : 550);
  auto col = new QVBoxLayout(d);
  col->setContentsMargins(0, 0, 0, 0);
  auto v = new QWebEngineView(profile, d);
  auto perms = manifest(e.path())["permissions"].toArray();
  v->setPage(new vela_tabs::PopupPage(
      e, tabsReaders.contains(e.id()) && perms.contains("tabs"), v));
  col->addWidget(v);
  QObject::connect(v->page(), &QWebEnginePage::windowCloseRequested, d,
                   &QDialog::close);
  QObject::connect(v, &QWebEngineView::urlChanged, d, [d, e](QUrl u) {
    if (u.scheme() != "chrome-extension" || u.host() != e.id())
      d->close();
  });
  v->load(url);
  d->show();
  return v;
}
static void show() {
  if (panel) {
    panel->raise();
    return;
  }
  QDialog d(win);
  panel = &d;
  d.setWindowTitle("Extensions");
  d.resize(610, 440);
  QVBoxLayout layout(&d);
  layout.setContentsMargins(20, 18, 20, 18);
  layout.setSpacing(12);
  auto head = new QLabel("Extensions");
  head->setStyleSheet("font:24px Gloock;color:#f5eee4");
  layout.addWidget(head);
  auto tools = new QHBoxLayout;
  layout.addLayout(tools);
  auto button = [&](QHBoxLayout *row, QString title, auto fn) {
    auto t = new FacetButton(title);
    t->setStyleSheet(
        "QPushButton{font:14px 'Adwaita Sans';background:#253445;padding:7px "
        "8px}QPushButton:hover{background:#32485c}QPushButton:disabled{"
        "background:#1b222a;color:#788593}");
    row->addWidget(t);
    QObject::connect(t, &QPushButton::clicked, &d, fn);
    return t;
  };
  button(tools, "From browser…", pick);
  button(tools, "Install folder…", [] {
    install(
        QFileDialog::getExistingDirectory(panel, "Choose Manifest V3 folder"));
  });
  button(tools, "Load once…", session);
  list = new QListWidget;
  list->setAccessibleName("Extensions");
  list->setStyleSheet(
      "QListWidget{background:#121c27;border:0}QListWidget::item{padding:10px}"
      "QListWidget::item:selected{background:#25384a}");
  layout.addWidget(list, 1);
  auto actions = new QHBoxLayout;
  layout.addLayout(actions);
  auto current = []() {
    return list && list->currentItem()
               ? find(list->currentItem()->data(Qt::UserRole).toString())
               : Info();
  };
  auto toggle = button(actions, "Enable", [=] {
    auto e = current();
    if (e.isEnabled() || confirm(panel, e.path(), "Enable this extension?"))
      enable(e, !e.isEnabled());
  });
  auto open = button(actions, "Open popup", [=] { popup(current()); });
  auto settings = button(actions, "Options", [=] { popup(current(), true); });
  auto remove = button(actions, "Remove", [=] {
    auto e = current();
    if (QMessageBox::question(panel, "Extensions",
                              "Remove this extension from Vela?",
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes)
      return;
    if (e.isInstalled()) {
      enable(e, false);
      manager->uninstallExtension(e);
    } else
      manager->unloadExtension(e);
  });
  notice = new QLabel("Manifest V3 · Local copies only · No automatic updates");
  notice->setTextFormat(Qt::PlainText);
  notice->setWordWrap(true);
  layout.addWidget(notice);
  auto update = [=] {
    auto e = current();
    toggle->setText(e.isEnabled() ? "Disable" : "Enable");
    toggle->setEnabled(e.isLoaded());
    open->setEnabled(e.isEnabled() && !e.actionPopupUrl().isEmpty());
    settings->setEnabled(!optionsUrl(e).isEmpty());
    remove->setEnabled(e.isLoaded() || e.isInstalled());
  };
  QObject::connect(list, &QListWidget::currentRowChanged, &d, update);
  refresh();
  update();
  d.exec();
}
} // namespace addons