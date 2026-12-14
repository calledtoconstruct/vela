#pragma once
#include <QWebEngineScript>
namespace markdown {
static void save() {
  QPointer<QWebEngineView> v = view();
  if (!v || !daily::webPage(v->url()) || v->page()->isLoading()) {
    win->statusBar()->showMessage("Open a web page and wait for it to load",
                                  4000);
    return;
  }
  const auto url = v->url();
  QFileDialog d(win, "Save page as Markdown");
  d.setAcceptMode(QFileDialog::AcceptSave);
  d.setNameFilter("Markdown files (*.md)");
  d.setDefaultSuffix("md");
  QString title = v->title()
                      .left(90)
                      .replace(QRegularExpression("[^\\p{L}\\p{N} _-]"), " ")
                      .simplified();
  d.selectFile((title.isEmpty() ? QString("Page") : title) + ".md");
  QObject::connect(v, &QWebEngineView::loadStarted, &d, &QDialog::reject);
  if (!d.exec() || !v || view() != v || v->url() != url ||
      d.selectedFiles().isEmpty())
    return;
  const auto path = d.selectedFiles().first();
  auto source = url.adjusted(QUrl::RemoveUserInfo | QUrl::RemoveQuery |
                             QUrl::RemoveFragment)
                    .toString(QUrl::FullyEncoded);
  v->page()->runJavaScript(
      R"MD((()=>{
const skip='script,style,noscript,template,form,input,button,select,textarea,iframe,object,embed,svg,canvas,[hidden],[contenteditable],[role=textbox],[aria-hidden=true]';
let count=0;
function text(n,pre=false){
 if(++count>80000)throw Error('Page too large');
 if(n.nodeType===3)return pre?n.data:n.data.replace(/\s+/gu,' ').replace(/([\\`*_\[\]<>#|~])/g,'\\$1');
 if(n.nodeType!==1||n.matches(skip)||n.isContentEditable)return '';
 const style=getComputedStyle(n);if(style.display==='none'||style.visibility!=='visible'||style.opacity==='0')return '';
 const tag=n.localName;
 const children=raw=>Array.from(n.childNodes,c=>text(c,raw)).join('');
 if(pre)return tag==='br'?'\n':children(true);
 if(tag==='pre'||tag==='code'){
   const s=children(true),mark='`'.repeat(Math.max(tag==='pre'?3:1,...(s.match(/`+/g)||[]).map(x=>x.length+1)));
   const lang=n.firstElementChild?.className?.match?.(/\blanguage-([\w+-]+)/)?.[1]||'';
   return tag==='pre'?`\n\n${mark}${lang}\n${s}\n${mark}\n\n`:`${mark} ${s} ${mark}`;
 }
 if(tag==='br')return '  \n';if(tag==='hr')return '\n\n---\n\n';
 if(tag==='img')return (n.alt||'').replace(/[\[\]<>*`_\\]/g,'\\$&');
 const inner=children(false);let s=inner.trim();if(!s)return inner;
 if(/^h[1-6]$/.test(tag))return '\n\n'+'#'.repeat(Number(tag[1]))+' '+s+'\n\n';
 if(tag==='a'){try{const u=new URL(n.getAttribute('href'),document.baseURI);if(n.hasAttribute('href')&&['http:','https:'].includes(u.protocol)&&!u.username&&!u.password)return `[${s}](<${u.href}>)`;}catch{}return s;}
 if(tag==='strong'||tag==='b')return '**'+s+'**';if(tag==='em'||tag==='i')return '*'+s+'*';
 if(tag==='blockquote')return '\n\n> '+s.replace(/\n/g,'\n> ')+'\n\n';
 if(tag==='li'){const list=n.parentElement;const prefix=list.localName==='ol'?(list.start+Array.prototype.indexOf.call(list.children,n))+'. ':'- ';return prefix+s.replace(/\n/g,'\n  ')+'\n';}
 if(tag==='td'||tag==='th')return s+' | ';
 if(['p','div','article','section','main','ul','ol','tr','figure','header','footer','aside'].includes(tag))return '\n\n'+s+'\n\n';
 return inner;
}
const result=text(document.body).trim();return result.length>4000000?'':result;
})())MD",
      QWebEngineScript::ApplicationWorld,
      [v, url, path, source,
       owner = QPointer<QMainWindow>(win)](const QVariant &result) {
        if (!owner || !v || v != view() || v->url() != url ||
            v->page()->isLoading())
          return;
        auto body = result.toString();
        if (body.trimmed().isEmpty()) {
          owner->statusBar()->showMessage(
              "No readable content or page too large", 5000);
          return;
        }
        auto data = ("Source: <" + source + ">\n\n" + body + "\n").toUtf8();
        QSaveFile file(path);
        bool ok = file.open(QIODevice::WriteOnly) &&
                  file.write(data) == data.size() && file.commit();
        owner->statusBar()->showMessage(
            ok ? "Markdown saved" : "Could not save Markdown", 5000);
      });
}
} // namespace markdown