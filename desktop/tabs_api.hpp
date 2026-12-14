#pragma once
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
// Only the dedicated extension popup receives this page class. Never attach it
// to web contents, private profiles, service workers or the shared profile.
namespace vela_tabs {
// Session-local IDs; the popup never receives the user's group names.
static int groupId(QWidget *widget) {
  const auto name = widget->property("group").toString();
  if (name.isEmpty())
    return -1;
  static QHash<QString, int> ids;
  auto it = ids.constFind(name);
  if (it != ids.cend())
    return it.value();
  int next = ids.size() + 1;
  ids.insert(name, next);
  return next;
}
static QJsonArray snapshot(bool details) {
  QJsonArray rows;
  for (int j = 0; j < tabs->count(); ++j) {
    auto w = tabs->widget(j);
    auto v = qobject_cast<QWebEngineView *>(w);
    bool current = j == tabs->currentIndex();
    QJsonObject row{
        {"id", w->property("id").toInt()},
        {"index", j},
        {"groupId", groupId(w)},
        {"frozen", v && v->page()->lifecycleState() ==
                            QWebEnginePage::LifecycleState::Frozen},
        {"active", current},
        {"highlighted", current},
        {"windowId", 1},
        {"incognito", false},
        {"status", v && v->page()->isLoading() ? "loading" : "complete"},
        {"audible", v && v->page()->recentlyAudible()},
        {"pinned", w->property("pinned").toBool()},
        {"discarded", w->property("pendingUrl").isValid() ||
                          (v && v->page()->lifecycleState() ==
                                    QWebEnginePage::LifecycleState::Discarded)},
        {"mutedInfo", QJsonObject{{"muted", v && v->page()->isAudioMuted()}}},
        {"width", w->width()},
        {"height", w->height()}};
    if (details) {
      if (!v) {
        row["title"] = tabs->tabText(j);
        row["url"] = w->property("pendingUrl").isValid()
                         ? w->property("pendingUrl").toString()
                         : QStringLiteral("about:blank");
      } else {
        auto u = v->url();
        if (u.scheme() == "https" || u.scheme() == "http") {
          row["url"] = u.toString(QUrl::RemoveUserInfo | QUrl::FullyEncoded);
          row["title"] = v->title();
          auto icon = v->iconUrl();
          if (icon.scheme() == "https" || icon.scheme() == "http")
            row["favIconUrl"] =
                icon.toString(QUrl::RemoveUserInfo | QUrl::FullyEncoded);
        }
      }
    }
    rows.append(row);
  }
  return rows;
}
class PopupPage final : public QWebEnginePage {
  QTimer boundsTimer;
  static bool focused() {
    // Each Vela window runs in its own process. Its dialogs count as focused.
    return QApplication::applicationState() == Qt::ApplicationActive &&
           !win->isMinimized();
  }
  static QJsonObject windowInfo() {
    const QRect frame = win->frameGeometry();
    QString state = win->isMinimized()    ? "minimized"
                    : win->isFullScreen() ? "fullscreen"
                    : win->isMaximized()  ? "maximized"
                                          : "normal";
    return {{"id", 1},
            {"incognito", false},
            {"type", "normal"},
            {"state", state},
            {"focused", focused()},
            {"left", frame.x()},
            {"top", frame.y()},
            {"width", frame.width()},
            {"height", frame.height()}};
  }
  void windowEvent(const QString &name) {
    if (!same(url()) || !enabledOwner())
      return;
    runJavaScript(
        QString("if(location.protocol==='chrome-extension:' && "
                "location.hostname===%1[0])window.dispatchEvent(new "
                "Event('vela:%2'));void 0")
            .arg(QString::fromUtf8(QJsonDocument(QJsonArray{owner})
                                       .toJson(QJsonDocument::Compact)),
                 name));
  }
  bool eventFilter(QObject *obj, QEvent *ev) override {
    if (obj == win &&
        (ev->type() == QEvent::Resize || ev->type() == QEvent::Move ||
         ev->type() == QEvent::WindowStateChange))
      boundsTimer.start();
    if (ev->type() == QEvent::DynamicPropertyChange) {
      auto prop =
          static_cast<QDynamicPropertyChangeEvent *>(ev)->propertyName();
      if ((obj == tabs && prop == "pinRevision") || prop == "group")
        queueUpdate();
    }
    return QWebEnginePage::eventFilter(obj, ev);
  }
  bool queued = false;
  QSet<QWebEngineView *> watched;
  void queueUpdate() {
    if (queued)
      return;
    queued = true;
    QTimer::singleShot(0, this, [this] {
      queued = false;
      for (int i = 0; i < tabs->count(); ++i) {
        auto widget = tabs->widget(i);
        widget->installEventFilter(this);
        auto v = qobject_cast<QWebEngineView *>(widget);
        if (!v || watched.contains(v))
          continue;
        watched.insert(v);
        connect(v->page(), &QWebEnginePage::lifecycleStateChanged, this,
                &PopupPage::queueUpdate);
        connect(v->page(), &QWebEnginePage::zoomFactorChanged, this,
                [this, v, old = v->zoomFactor()](qreal current) mutable {
                  const auto prior = old;
                  old = current;
                  if (qFuzzyCompare(prior, current) || tabs->indexOf(v) < 0 ||
                      !same(url()) || !enabledOwner())
                    return;
                  QJsonObject data{{"tabId", v->property("id").toInt()},
                                   {"oldZoomFactor", prior},
                                   {"newZoomFactor", current},
                                   {"zoomSettings", zoomSettings()}};
                  runJavaScript(
                      QStringLiteral(
                          "if(location.protocol==='chrome-extension:' && "
                          "location.hostname===%1[0])window.dispatchEvent(new "
                          "CustomEvent('vela:zoom-change',{detail:%2}));void 0")
                          .arg(QString::fromUtf8(
                                   QJsonDocument(QJsonArray{owner})
                                       .toJson(QJsonDocument::Compact)),
                               QString::fromUtf8(QJsonDocument(data).toJson(
                                   QJsonDocument::Compact))));
                });
        connect(v, &QObject::destroyed, this, [this, v] {
          watched.remove(v);
          queueUpdate();
        });
        connect(v, &QWebEngineView::urlChanged, this, &PopupPage::queueUpdate);
        connect(v, &QWebEngineView::titleChanged, this,
                &PopupPage::queueUpdate);
        connect(v->page(), &QWebEnginePage::audioMutedChanged, this,
                &PopupPage::queueUpdate);
        connect(v->page(), &QWebEnginePage::recentlyAudibleChanged, this,
                &PopupPage::queueUpdate);
        connect(v, &QWebEngineView::loadStarted, this, &PopupPage::queueUpdate);
        connect(v, &QWebEngineView::loadFinished, this,
                &PopupPage::queueUpdate);
        connect(v, &QWebEngineView::iconUrlChanged, this,
                &PopupPage::queueUpdate);
      }
      if (same(url()))
        runJavaScript(
            "window.dispatchEvent(new Event('vela:tabs-changed'));void 0");
    });
  }
  static QJsonObject zoomSettings() {
    return {{"mode", "automatic"},
            {"scope", "per-origin"},
            {"defaultZoomFactor", siteZoom::standard() / 100.}};
  }
  bool enabledOwner() const {
    if (profile()->isOffTheRecord() || profile() != ::profile)
      return false;
    for (const auto &e : profile()->extensionManager()->extensions())
      if (e.id() == owner && e.isLoaded() && e.isEnabled())
        return true;
    return false;
  }
  const QString owner;
  const bool details;
  bool same(const QUrl &u) const {
    return u.scheme() == "chrome-extension" && u.host() == owner &&
           u.userInfo().isEmpty() && u.port() == -1;
  }
  bool acceptNavigationRequest(const QUrl &u, NavigationType type,
                               bool main) override {
    return (!main || same(u)) &&
           QWebEnginePage::acceptNavigationRequest(u, type, main);
  }
  bool javaScriptPrompt(const QUrl &origin, const QString &message,
                        const QString &initial, QString *out) override {
    const bool settings = message == "vela.tabs.zoomSettings.v1";
    if (message != "vela.tabs.read.v1" && message != "vela.tabs.zoom.v1" &&
        !settings && message != "vela.windows.read.v1")
      return QWebEnginePage::javaScriptPrompt(origin, message, initial, out);
    if (!out || !same(origin) || !same(url()) || !enabledOwner())
      return false;
    if (message == "vela.windows.read.v1") {
      *out = QString::fromUtf8(
          QJsonDocument(windowInfo()).toJson(QJsonDocument::Compact));
      return true;
    }
    if (message == "vela.tabs.read.v1") {
      *out = QString::fromUtf8(
          QJsonDocument(snapshot(details)).toJson(QJsonDocument::Compact));
      return true;
    }
    for (int j = 0; j < tabs->count(); ++j) {
      auto w = tabs->widget(j);
      if (initial.isEmpty() ? j != tabs->currentIndex()
                            : w->property("id").toString() != initial)
        continue;
      if (settings) {
        *out = QString::fromUtf8(
            QJsonDocument(zoomSettings()).toJson(QJsonDocument::Compact));
        return true;
      }
      auto v = qobject_cast<QWebEngineView *>(w);
      *out = QString::number(
          v ? v->zoomFactor()
            : siteZoom::percent(QUrl(w->property("pendingUrl").toString())) /
                  100.);
      return true;
    }
    return false;
  }

public:
  PopupPage(const QWebEngineExtensionInfo &e, bool allowed, QObject *parent)
      : QWebEnginePage(::profile, parent), owner(e.id()), details(allowed) {
    tabs->installEventFilter(this);
    win->installEventFilter(this);
    boundsTimer.setSingleShot(true);
    boundsTimer.setInterval(100);
    connect(&boundsTimer, &QTimer::timeout, this,
            [this] { windowEvent("window-bounds"); });
    connect(qApp, &QGuiApplication::applicationStateChanged, this,
            [this] { windowEvent("window-focus"); });
    QWebEngineScript script;
    script.setName("Vela · Tabs");
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(false);
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setSourceCode(QString::fromUtf8(R"VJS((()=>{
 'use strict';
 if(location.protocol!=='chrome-extension:'||location.hostname!=='__OWNER__'||!globalThis.chrome)return;
 const ask=window.prompt.bind(window);
 const api=chrome.tabs??(chrome.tabs={});
 const read=()=>{const s=ask('vela.tabs.read.v1','');if(!s)throw Error('Tab data unavailable');return JSON.parse(s)};
 const glob=(p,s)=>{let pos=0,parts=p.split('*');if(!s.startsWith(parts[0]))return false;if(parts.length===1)return p===s;pos=parts[0].length;for(let i=1;i<parts.length-1;i++){let k=s.indexOf(parts[i],pos);if(k<0)return false;pos=k+parts[i].length}return s.slice(pos).endsWith(parts.at(-1))};
 const matches=(p,s)=>{if(!s||!/^https?:/.test(s))return false;if(p==='<all_urls>')return true;const m=/^(https?|\*):\/\/([^/]+)(\/.*)$/.exec(p);if(!m)return false;const u=new URL(s),h=m[2].toLowerCase();return(m[1]==='*'||m[1]+':'===u.protocol)&&(h==='*'||h===u.hostname||(h.startsWith('*.')&&(u.hostname===h.slice(2)||u.hostname.endsWith(h.slice(1)))))&&glob(m[3],u.pathname+u.search)};
 function filter(t,q){return Object.entries(q).every(([k,v])=>{if(v===undefined)return true;switch(k){case 'currentWindow':case 'lastFocusedWindow':return v===true;case 'windowType':return v==='normal';case 'windowId':return v===1||v===-2;case 'url':return [].concat(v).some(p=>matches(p,t.url));case 'title':return typeof t.title==='string'&&glob(v,t.title);case 'muted':return t.mutedInfo.muted===v;case 'groupId':case 'frozen':case 'active':case 'index':case 'status':case 'pinned':case 'highlighted':case 'audible':case 'discarded':return t[k]===v;default:throw Error('Unsupported tabs.query filter: '+k)}})}
 function add(name,fn){if(typeof api[name]==='function')return;Object.defineProperty(api,name,{enumerable:true,configurable:true,value:(...a)=>{const cb=typeof a.at(-1)==='function'?a.pop():null;const result=Promise.resolve().then(()=>fn(...a));if(!cb)return result;result.then(cb,()=>cb(undefined));}})}
 add('query',(q={})=>read().filter(t=>filter(t,q)));
 add('get',id=>{const t=read().find(t=>t.id===id);if(!t)throw Error('No tab with id: '+id);return t});
 add('getZoom',id=>{if(id!==undefined&&!Number.isInteger(id))throw TypeError('Expected a tab ID');const factor=Number(ask('vela.tabs.zoom.v1',id===undefined?'':String(id)));if(!(factor>0))throw Error('No matching tab');return factor});
 add('getZoomSettings',id=>{if(id!==undefined&&!Number.isInteger(id))throw TypeError('Expected a tab ID');const data=ask('vela.tabs.zoomSettings.v1',id===undefined?'':String(id));if(!data)throw Error('No matching tab');return JSON.parse(data)});
 add('getCurrent',()=>undefined);
 add('getSelected',(windowId=-2)=>read().find(t=>t.active&&filter(t,{windowId})));
 add('getAllInWindow',(windowId=-2)=>read().filter(t=>filter(t,{windowId})));
 const windows=chrome.windows??(chrome.windows={});
 for(const [obj,key,value] of [[api,'TAB_ID_NONE',-1],[windows,'WINDOW_ID_NONE',-1],[windows,'WINDOW_ID_CURRENT',-2]])if(!(key in obj))Object.defineProperty(obj,key,{value,enumerable:true});
 const currentWindow=(o={})=>{
   const value=ask('vela.windows.read.v1','');if(!value)throw Error('Window data unavailable');const w=JSON.parse(value);
   if(o.populate)w.tabs=read();return w;
 };
 function windowApi(k,f){if(typeof windows[k]==='function')return;Object.defineProperty(windows,k,{configurable:true,enumerable:true,value:(...args)=>{const cb=typeof args.at(-1)==='function'?args.pop():null;const result=Promise.resolve().then(()=>f(...args));if(!cb)return result;result.then(cb,()=>cb(undefined));}})}
 windowApi('getCurrent',currentWindow);windowApi('getLastFocused',currentWindow);
 windowApi('get',(id,o)=>{if(id!==1&&id!==-2)throw Error('No such window');return currentWindow(o)});
 windowApi('getAll',(o={})=>o.windowTypes&&!o.windowTypes.includes('normal')?[]:[currentWindow(o)]);
 const listeners=new Map();
 for(const name of ['onBoundsChanged','onFocusChanged','onMoved','onActivated','onCreated','onUpdated','onRemoved','onHighlighted','onZoomChange']){
   const receiver=(name==='onBoundsChanged'||name==='onFocusChanged')?windows:api;
   if(receiver[name])continue;
   const set=new Set();listeners.set(name,set);
   receiver[name]={addListener(fn){if(typeof fn!=='function')throw TypeError('Expected function');set.add(fn)},removeListener(fn){set.delete(fn)},hasListener(fn){return set.has(fn)},hasListeners(){return set.size>0}};
 }
 function emit(name,...args){for(const fn of [...(listeners.get(name)||[])]){try{fn(...structuredClone(args))}catch(err){console.error(err)}}}
 window.addEventListener('vela:window-bounds',()=>{if(listeners.get('onBoundsChanged')?.size)emit('onBoundsChanged',currentWindow())});
 window.addEventListener('vela:window-focus',()=>{if(listeners.get('onFocusChanged')?.size)emit('onFocusChanged',currentWindow().focused?1:-1)});
 window.addEventListener('vela:tab-moved',e=>emit('onMoved',e.detail.id,e.detail.info));
 window.addEventListener('vela:zoom-change',e=>emit('onZoomChange',e.detail));
 function snapshot(){return new Map(read().map(t=>[t.id,t]))}
 let prev;
 const listen=()=>{try{prev=snapshot()}catch{}};
 document.addEventListener('DOMContentLoaded',listen,{once:true});
 window.addEventListener('vela:tabs-changed',()=>{
   let next;try{next=snapshot()}catch{return}
   const before=prev;prev=next;if(!before)return;
   for(const [id,t] of before)if(!next.has(id))emit('onRemoved',id,{windowId:1,isWindowClosing:false});
   for(const [id,t] of next){const old=before.get(id);
     if(!old)emit('onCreated',t);
     else {const changes={};if(t.mutedInfo.muted!==old.mutedInfo.muted)changes.mutedInfo=t.mutedInfo;for(const k of ['status','title','url','favIconUrl','audible','discarded','pinned','groupId','frozen'])if(t[k]!==old[k]&&t[k]!==undefined)changes[k]=t[k];if(Object.keys(changes).length)emit('onUpdated',id,changes,t)}
     if(t.active&&!old?.active){emit('onActivated',{tabId:id,windowId:1});emit('onHighlighted',{tabIds:[id],windowId:1})}
   }
 });
 })())VJS")
                             .replace("__OWNER__", owner));
    scripts().insert(script);
    connect(tabs, &QTabWidget::currentChanged, this, &PopupPage::queueUpdate);
    connect(tabs->tabBar(), &QTabBar::tabMoved, this, [this](int from, int to) {
      queueUpdate();
      auto w = tabs->widget(to);
      if (!w || from == to || !same(url()) || !enabledOwner())
        return;
      QJsonObject data{
          {"id", w->property("id").toInt()},
          {"info",
           QJsonObject{{"windowId", 1}, {"fromIndex", from}, {"toIndex", to}}}};
      runJavaScript(
          QString("if(location.protocol==='chrome-extension:' && "
                  "location.hostname===%1[0])window.dispatchEvent(new "
                  "CustomEvent('vela:tab-moved',{detail:%2}));void 0")
              .arg(QString::fromUtf8(QJsonDocument(QJsonArray{owner})
                                         .toJson(QJsonDocument::Compact)),
                   QString::fromUtf8(
                       QJsonDocument(data).toJson(QJsonDocument::Compact))));
    });
    connect(this, &QWebEnginePage::loadFinished, this, &PopupPage::queueUpdate);
    queueUpdate();
  }
};
} // namespace vela_tabs