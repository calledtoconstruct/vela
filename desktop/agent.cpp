#include <QApplication>
#include <QTimer>
#include <QWebEngineDownloadRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineSettings>
#include <QWebEngineUrlRequestInterceptor>
extern "C" int emit_snapshot(const char *, char *, size_t);
class Origin final : public QWebEngineUrlRequestInterceptor {
public:
  QUrl root;
  void interceptRequest(QWebEngineUrlRequestInfo &r) override {
    auto u = r.requestUrl();
    if (u.scheme() != "https" || u.host() != root.host() ||
        u.port(443) != root.port(443) || !u.userInfo().isEmpty() ||
        r.requestMethod() != "GET")
      r.block(true);
  }
};
class Reader final : public QWebEnginePage {
public:
  using QWebEnginePage::QWebEnginePage;
  void javaScriptAlert(const QUrl &, const QString &) override {}
  bool javaScriptConfirm(const QUrl &, const QString &) override {
    return false;
  }
  bool javaScriptPrompt(const QUrl &, const QString &, const QString &,
                        QString *) override {
    return false;
  }
  void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &,
                                int, const QString &) override {}
};
extern "C" int snapshot(const char *address) {
  char name[] = "vela-agent";
  char *argv[] = {name, nullptr};
  int argc = 1;
  qputenv("QT_QPA_PLATFORM", "offscreen");
  qputenv("QT_QUICK_BACKEND", "software");
  qputenv("QTWEBENGINE_CHROMIUM_FLAGS", "--disable-gpu");
  qunsetenv("QTWEBENGINE_REMOTE_DEBUGGING");
  QApplication app(argc, argv);
  Origin guard;
  guard.root = QUrl::fromEncoded(address, QUrl::StrictMode);
  if (!guard.root.isValid())
    return 4;
  QWebEngineProfile profile;
  profile.setUrlRequestInterceptor(&guard);
  Reader page(&profile);
  page.settings()->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows,
                                false);
  page.settings()->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, false);
  page.settings()->setAttribute(QWebEngineSettings::AutoLoadImages, false);
  QObject::connect(&profile, &QWebEngineProfile::downloadRequested, &app,
                   [](QWebEngineDownloadRequest *r) { r->cancel(); });
  QTimer deadline;
  deadline.setSingleShot(true);
  deadline.setInterval(20000);
  QObject::connect(&deadline, &QTimer::timeout, &app, [&] { app.exit(3); });
  std::function<void(bool)> capture;
  capture = [&](bool ok) {
    if (!ok) {
      app.exit(4);
      return;
    }
    page.runJavaScript(
        R"JS((()=>{const text=document.body?.innerText||'';return JSON.stringify({url:location.href.slice(0,4096),title:document.title.slice(0,512),text:text.slice(0,20000),truncated:text.length>20000,links:Array.from(document.links).slice(0,100).filter(a=>a.href.length<=4096).map(a=>({label:a.innerText.slice(0,180),href:a.href}))})})())JS",
        QWebEngineScript::ApplicationWorld, [&](QVariant v) {
          if (!v.isValid())
            return;
          deadline.stop();
          char dest[4097] = {};
          int op = emit_snapshot(v.toString().toUtf8(), dest, sizeof dest);
          if (op <= 0) {
            app.exit(op == 0 ? 0 : 4);
            return;
          }
          deadline.start();
          QUrl next = QUrl::fromEncoded(dest, QUrl::StrictMode);
          QTimer::singleShot(0, &page, [&, op, next] {
            if (op == 2 || page.url().adjusted(QUrl::RemoveFragment) ==
                               next.adjusted(QUrl::RemoveFragment)) {
              if (op == 1 && next != page.url())
                page.setUrl(next);
              capture(true);
            } else
              page.load(next);
          });
        });
  };
  QObject::connect(&page, &QWebEnginePage::loadFinished, &app, capture);
  deadline.start();
  page.load(guard.root);
  return app.exec();
}