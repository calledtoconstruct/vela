#pragma once
#include <QWebEngineGlobalSettings>
namespace privacy {
static bool gpc = false;
static QString resolver;
static bool valid(const QString &url) {
  QUrl u(url, QUrl::StrictMode);
  return u.isValid() && u.scheme() == "https" && !u.host().isEmpty() &&
         u.userInfo().isEmpty() && !u.hasFragment() && u.port() != 0 &&
         !url.contains(QRegularExpression("\\s"));
}
static bool start() {
  using namespace QWebEngineGlobalSettings;
  QSettings f(prefFile(), QSettings::IniFormat);
  gpc = f.value("privacy/gpc", false).toBool();
  resolver = f.value("privacy/doh").toString();
  return resolver.isEmpty() ||
         (valid(resolver) &&
          setDnsMode({SecureDnsMode::SecureOnly, {resolver}}));
}
static void install(QWebEngineProfile *p) {
  if (!gpc)
    return;
  QWebEngineScript signal;
  signal.setName("Vela · Global Privacy Control");
  signal.setInjectionPoint(QWebEngineScript::DocumentCreation);
  signal.setRunsOnSubFrames(true);
  signal.setWorldId(QWebEngineScript::MainWorld);
  signal.setSourceCode(
      "if(location.protocol==='https:'||location.protocol==='http:')Object."
      "defineProperty(Navigator.prototype,'globalPrivacyControl',{get:()=>true,"
      "enumerable:true});");
  p->scripts()->insert(signal);
}
static void panel() {
  QDialog d(win);
  d.setWindowTitle("Network privacy");
  d.resize(win ? qMin(win->width() - 16, 480) : 480, 430);
  QVBoxLayout l(&d);
  l.setContentsMargins(20, 18, 20, 18);
  l.setSpacing(12);
  auto label = [&](QString text) {
    auto w = new QLabel(text);
    w->setTextFormat(Qt::PlainText);
    w->setWordWrap(true);
    l.addWidget(w);
    return w;
  };
  label("Network privacy")->setStyleSheet("font-size:18px;font-weight:600");
  QSettings f(prefFile(), QSettings::IniFormat);
  auto checkbox = [&](QString title, bool checked) {
    auto c = new QCheckBox(title);
    c->setChecked(checked);
    l.addWidget(c);
    return c;
  };
  auto signal = checkbox("Send Global Privacy Control",
                         f.value("privacy/gpc", false).toBool());
  label("Ask websites not to sell or share your personal data. Not all sites "
        "honor this request.");
  const auto saved = f.value("privacy/doh").toString();
  auto secure = checkbox("Use DNS over HTTPS", !saved.isEmpty());
  auto address = new QLineEdit(saved);
  address->setAccessibleName("DNS endpoint");
  address->setPlaceholderText("https://resolver.example/dns-query");
  address->setEnabled(secure->isChecked());
  auto presets = new QWidget;
  auto choices = new QHBoxLayout(presets);
  choices->setContentsMargins(0, 0, 0, 0);
  for (const auto &[name, url] : QList<QPair<QString, QString>>{
           {"Quad9", "https://dns.quad9.net/dns-query"},
           {"Cloudflare", "https://cloudflare-dns.com/dns-query"}}) {
    auto btn = new FacetButton(name);
    btn->setAutoDefault(false);
    choices->addWidget(btn);
    QObject::connect(btn, &QPushButton::clicked, &d, [address, endpoint = url] {
      address->setText(endpoint);
      address->setFocus();
      address->selectAll();
    });
  }
  presets->setEnabled(secure->isChecked());
  l.addWidget(presets);
  l.addWidget(address);
  QObject::connect(secure, &QCheckBox::toggled, &d, [=](bool on) {
    address->setEnabled(on);
    presets->setEnabled(on);
    if (on) {
      address->setFocus();
      address->selectAll();
    }
  });
  label("Your provider sees domain queries. No fallback if it fails. Resolving "
        "the provider’s own hostname may use system DNS.");
  auto status =
      label(resolver.isEmpty()
                ? "Active: system DNS. Restart Vela after saving."
                : "Active: strict DNS over HTTPS. Restart Vela after saving.");
  auto info = status->text();
  QObject::connect(address, &QLineEdit::textChanged, &d,
                   [=] { status->setText(info); });
  QObject::connect(secure, &QCheckBox::toggled, &d,
                   [=] { status->setText(info); });
  d.setStyleSheet("QDialog{background:#101b27} QLabel,QCheckBox{background:transparent;color:#d7e3ed} "
                  "QPushButton{font:14px 'Adwaita Sans';padding:7px 14px;background:#1e3041;border:1px "
                  "solid #405469;color:#e5edf6} "
                  "QPushButton:hover,QPushButton:focus{border-color:#ff9968} "
                  "QPushButton:disabled{color:#8493a3} "
                  "QLineEdit{padding:7px;background:#0b1520;color:white;border:"
                  "1px solid #405469} QLineEdit:focus{border-color:#ff9968}");
  auto row = new QHBoxLayout;
  l.addStretch();
  l.addLayout(row);
  row->addStretch();
  auto cancel = new FacetButton("Cancel");
  auto save = new FacetButton("Save");
  row->addWidget(cancel);
  row->addWidget(save);
  QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
  QObject::connect(save, &QPushButton::clicked, &d, [&] {
    auto url = secure->isChecked() ? address->text().trimmed() : QString();
    if (secure->isChecked() && !valid(url)) {
      status->setText("Enter a valid HTTPS resolver URL.");
      address->setFocus();
      address->selectAll();
      return;
    }
    f.setValue("privacy/gpc", signal->isChecked());
    f.setValue("privacy/doh", url);
    f.sync();
    if (f.status() != QSettings::NoError) {
      status->setText("Could not save network preferences.");
      return;
    }
    d.accept();
    if (win)
      win->statusBar()->showMessage(
          "Restart Vela to apply network preferences.", 6000);
  });
  d.exec();
}
} // namespace privacy