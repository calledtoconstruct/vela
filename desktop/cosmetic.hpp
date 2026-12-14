#pragma once
#include <QWebEngineScript>
extern "C" size_t cosmetic_css(const char *, unsigned char *, size_t);
static void stylePage(QWebEngineView *v) {
  const auto url = v->url();
  const auto site = Protection::origin(url);
  if (site.isEmpty() || !guard->enabled || guard->paused(site))
    return;
  QByteArray css(1048576, Qt::Uninitialized);
  auto length =
      cosmetic_css(url.toEncoded().constData(),
                   reinterpret_cast<unsigned char *>(css.data()), css.size());
  if (!length)
    return;
  css.resize(length);
  const auto args =
      QJsonDocument(QJsonArray{site, QString::fromUtf8(url.toEncoded()),
                               QString::fromLatin1(css)})
          .toJson(QJsonDocument::Compact);
  v->page()->runJavaScript(QStringLiteral(R"JS((([origin,url,css])=>{
 if(document.contentType!=='text/html'||location.origin!==origin||location.href!==new URL(url).href)return;
 const sheet=new CSSStyleSheet();sheet.replaceSync(css);
 document.adoptedStyleSheets=[...document.adoptedStyleSheets,sheet];
 })(%1))JS")
                               .arg(QString::fromUtf8(args)),
                           QWebEngineScript::ApplicationWorld);
}
static void watchStyles(QWebEngineView *v) {
  QObject::connect(v, &QWebEngineView::loadFinished, v, [v](bool ok) {
    if (ok)
      stylePage(v);
  });
}