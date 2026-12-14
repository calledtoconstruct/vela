#define QT_NO_KEYWORDS
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QtWidgets>
#include <libsecret/secret.h>
namespace {
const SecretSchema vaultSchema = {"org.vela.LocalPassword",
                                  SECRET_SCHEMA_NONE,
                                  {{"slot", SECRET_SCHEMA_ATTRIBUTE_STRING},
                                   {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}}};
QByteArray slotKey(QUrl u, QString user) {
  if (u.scheme() != "https" || u.host().isEmpty() || !u.userInfo().isEmpty() ||
      user.trimmed().isEmpty())
    return {};
  auto data = QUrl::toAce(u.host()) + ":" + QByteArray::number(u.port(443)) +
              "/" + user.toUtf8();
  return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}
bool storeSecret(const QByteArray &key, const QByteArray &value,
                 const char *collection) {
  if (key.isEmpty() || value.isEmpty() || value.contains('\0'))
    return false;
  return secret_password_store_sync(
      &vaultSchema, collection, "Vela · Website login", value.constData(),
      nullptr, nullptr, "slot", key.constData(), nullptr);
}
gchar *lookupSecret(const QByteArray &key) {
  return key.isEmpty()
             ? nullptr
             : secret_password_lookup_sync(&vaultSchema, nullptr, nullptr,
                                           "slot", key.constData(), nullptr);
}
bool removeSecret(const QByteArray &key) {
  return !key.isEmpty() &&
         secret_password_clear_sync(&vaultSchema, nullptr, nullptr, "slot",
                                    key.constData(), nullptr);
}
} // namespace
extern "C" void managePassword(QWidget *parent, QWebEngineView *view) {
  if (!view || view->url().scheme() != "https" ||
      view->url().host().isEmpty() || view->page()->isLoading()) {
    QMessageBox::information(parent, "Passwords", "Open an HTTPS page first.");
    return;
  }
  QPointer<QWebEngineView> page = view;
  const auto url = view->url();
  QDialog d(parent);
  d.setWindowTitle("Passwords");
  d.setMinimumWidth(340);
  QVBoxLayout col(&d);
  QLabel site;
  site.setTextFormat(Qt::PlainText);
  site.setText(url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery |
                            QUrl::RemoveFragment | QUrl::RemoveUserInfo)
                   .toString(QUrl::FullyEncoded));
  site.setWordWrap(true);
  col.addWidget(&site);
  QLabel note(
      "Only logins you save here are available. Nothing is sent to the page.");
  note.setWordWrap(true);
  col.addWidget(&note);
  QLineEdit user, pass;
  user.setPlaceholderText("Username or email");
  user.setAccessibleName("Username");
  pass.setPlaceholderText("Password");
  pass.setAccessibleName("Password");
  pass.setEchoMode(QLineEdit::Password);
  pass.setContextMenuPolicy(Qt::NoContextMenu);
  col.addWidget(&user);
  col.addWidget(&pass);
  QLabel status;
  status.setWordWrap(true);
  col.addWidget(&status);
  QPushButton load("Load from keyring"), show("Hold to reveal"),
      save("Save password"), erase("Remove login");
  for (auto t : {&load, &show, &save, &erase}) {
    t->setAutoDefault(false);
    col.addWidget(t);
  }
  auto key = [&]() {
    return page && page->url() == url ? slotKey(url, user.text())
                                      : QByteArray();
  };
  QObject::connect(view, &QWebEngineView::urlChanged, &d, &QDialog::reject);
  QObject::connect(&user, &QLineEdit::textChanged, &d, [&] {
    pass.clear();
    status.clear();
  });
  QObject::connect(&show, &QPushButton::pressed, &d,
                   [&] { pass.setEchoMode(QLineEdit::Normal); });
  QObject::connect(&show, &QPushButton::released, &d,
                   [&] { pass.setEchoMode(QLineEdit::Password); });
  QObject::connect(&load, &QPushButton::clicked, &d, [&] {
    pass.clear();
    auto secret = lookupSecret(key());
    if (secret) {
      pass.setText(QString::fromUtf8(secret));
      secret_password_free(secret);
      status.setText("Loaded for this site and username.");
    } else
      status.setText("Login not found or keyring unavailable.");
  });
  QObject::connect(&save, &QPushButton::clicked, &d, [&] {
    auto k = key();
    if (k.isEmpty() || pass.text().isEmpty()) {
      status.setText("Enter a username and password.");
      return;
    }
    if (QMessageBox::question(
            &d, "Save login",
            "Save in the system keyring? This replaces any existing Vela "
            "password for this site and username.",
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) != QMessageBox::Yes)
      return;
    auto secret = pass.text().toUtf8();
    bool ok = storeSecret(k, secret, SECRET_COLLECTION_DEFAULT);
    secret.fill(0);
    if (ok)
      pass.clear();
    status.setText(ok ? "Saved in the system keyring."
                      : "Could not save. Check the system keyring.");
  });
  QObject::connect(&erase, &QPushButton::clicked, &d, [&] {
    if (key().isEmpty())
      return;
    if (QMessageBox::question(&d, "Remove login",
                              "Remove this Vela login from the system keyring?",
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) == QMessageBox::Yes) {
      auto ok = removeSecret(key());
      pass.clear();
      status.setText(ok ? "Removed." : "No matching login removed.");
    }
  });
  d.exec();
  pass.clear();
}
#ifdef VELA_UI_TESTS
extern "C" bool vaultTest() {
  auto key = slotKey(QUrl("https://example.test/a"), "fixture");
  if (key != slotKey(QUrl("https://example.test:443/b"), "fixture") ||
      key == slotKey(QUrl("https://example.test:444/"), "fixture") ||
      !slotKey(QUrl("http://example.test"), "fixture").isEmpty())
    return false;
  auto mock = QUuid::createUuid().toByteArray();
  if (!storeSecret(key, mock, SECRET_COLLECTION_SESSION))
    return false;
  auto s = lookupSecret(key);
  bool ok = s && mock == s;
  if (s)
    secret_password_free(s);
  return ok && removeSecret(key) && !lookupSecret(key);
}
#endif