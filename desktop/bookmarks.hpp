#pragma once
class BarControl : public QPushButton {
public:
  enum Kind { Library, Link, Overflow };
  Kind kind;
  QIcon siteIcon;
  bool hovered = false;
  void enterEvent(QEnterEvent *e) override {
    QPushButton::enterEvent(e);
    hovered = true;
    update();
  }
  void leaveEvent(QEvent *e) override {
    QPushButton::leaveEvent(e);
    hovered = false;
    update();
  }
  BarControl(Kind k, QWidget *parent) : QPushButton(parent), kind(k) {
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool hot = hovered || isDown();
    if (hot || hasFocus()) {
      auto shape = facet(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 4);
      if (hot)
        p.fillPath(shape, QColor(210, 230, 255, isDown() ? 44 : 24));
      if (hasFocus()) {
        p.setPen(ember());
        p.drawPath(shape);
      }
    }
    p.setPen(QPen(QColor("#becbd9"), 1.45, Qt::SolidLine, Qt::RoundCap,
                  Qt::RoundJoin));
    if (kind == Library) {
      for (int x : {8, 17})
        for (int y : {6, 15})
          p.drawRoundedRect(QRectF(x + .5, y + .5, 6, 6), 1, 1);
    }
    if (kind == Overflow) {
      for (int x : {10, 15}) {
        QPainterPath a;
        a.moveTo(x, 10);
        a.lineTo(x + 4, 14);
        a.lineTo(x, 18);
        p.drawPath(a);
      }
    }
    if (kind == Link) {
      if (!siteIcon.isNull())
        siteIcon.paint(&p, QRect(7, 6, 16, 16));
      else {
        p.setPen(QPen(QColor("#96aabe"), 1.2));
        p.drawEllipse(QPointF(15, 14), 7, 7);
        p.drawEllipse(QPointF(15, 14), 3, 7);
        p.drawLine(8, 14, 22, 14);
      }
    }
    p.setFont(font());
    p.setPen(hot ? Qt::white : QColor(kind == Link ? "#d3dee9" : "#f0f3f6"));
    int left = kind == Link ? 31 : kind == Library ? 28 : 25;
    p.drawText(rect().adjusted(left, 0, -4, 0),
               Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text());
  }
};
class BookmarkLink final : public BarControl {
public:
  const QString url;
  BookmarkLink(QString u, QWidget *owner) : BarControl(Link, owner), url(u) {
    QUrl parsed(url);
    QString name = parsed.host();
    if (name.startsWith("www."))
      name.remove(0, 4);
    if (!parsed.fileName().isEmpty())
      name += " / " + parsed.fileName();
    setAccessibleName(name);
    setToolTip(Qt::convertFromPlainText(url));
    setCursor(Qt::PointingHandCursor);
    ensurePolished();
    setText(fontMetrics().elidedText(name, Qt::ElideMiddle, 148));
    setFixedSize(fontMetrics().horizontalAdvance(text()) + 39, 28);
    connect(this, &QPushButton::clicked, this, [this] {
      open(QApplication::keyboardModifiers().testFlag(Qt::ControlModifier));
    });
  }
  bool lookedUp = false;
  void showEvent(QShowEvent *e) override {
    QPushButton::showEvent(e);
    if (lookedUp || !profile || !siteIcon.isNull())
      return;
    lookedUp = true;
    const QUrl page(url);
    for (int i = 0; i < tabs->count(); ++i) {
      auto v = qobject_cast<QWebEngineView *>(tabs->widget(i));
      if (v && v->url() == page && !v->icon().isNull()) {
        siteIcon = v->icon();
        update();
        return;
      }
    }
    if (profile->isOffTheRecord())
      return;
    profile->requestIconForPageURL(
        page, 32,
        [self = QPointer<BookmarkLink>(this)](const QIcon &img, const QUrl &,
                                              const QUrl &) {
          if (self && self->siteIcon.isNull() && !img.isNull()) {
            self->siteIcon = img;
            self->update();
          }
        });
  }
  void open(bool fresh) { post(fresh ? 8 : 3, fresh ? 0 : id(), url); }
  void mousePressEvent(QMouseEvent *e) override {
    if (e->button() == Qt::MiddleButton) {
      e->accept();
      return;
    }
    QPushButton::mousePressEvent(e);
  }
  void mouseReleaseEvent(QMouseEvent *e) override {
    if (e->button() == Qt::MiddleButton &&
        rect().contains(e->position().toPoint())) {
      open(true);
      e->accept();
      return;
    }
    QPushButton::mouseReleaseEvent(e);
  }
  void contextMenuEvent(QContextMenuEvent *e) override {
    QMenu menu;
    auto other = menu.addAction("Open in new tab");
    auto copy = menu.addAction("Copy address");
    menu.addSeparator();
    auto remove = menu.addAction("Remove bookmark");
    auto target = url;
    auto selected = menu.exec(e->globalPos());
    if (selected == other)
      post(8, 0, target);
    else if (selected == copy)
      QApplication::clipboard()->setText(target);
    else if (selected == remove)
      post(5, 0, target);
  }
};
class BookmarksBar final : public QWidget {
public:
  QList<BookmarkLink *> links;
  QPushButton *all, *more;
  int shown = 0;
  QLabel *hint;
  int total = 0;
  BookmarksBar() {
    setObjectName("marksBar");
    setAccessibleName("Bookmarks bar");
    setFixedHeight(36);
    setMinimumWidth(0);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setStyleSheet(
        "QWidget#marksBar{background:transparent}#marksBar "
        "QPushButton{font:13px 'Adwaita "
        "Sans';color:#cedae6;border:0;padding:0;min-height:0;min-width:0;"
        "background:transparent}#marksBar "
        "QLabel{font:12px 'Adwaita "
        "Sans';background:transparent;color:#9daebe}");
    all = new BarControl(BarControl::Library, this);
    more = new BarControl(BarControl::Overflow, this);
    more->setAccessibleName("More bookmarks");
    connect(more, &QPushButton::clicked, this, [this] { post(6, shown + 1); });
    all->setAccessibleName("All bookmarks");
    all->setToolTip("All bookmarks    Ctrl+Shift+O");
    all->setCursor(Qt::PointingHandCursor);
    connect(all, &QPushButton::clicked, this, [] { post(6, 0); });
    hint = new QLabel("Press Ctrl+D to bookmark this page", this);
    arrange();
  }
  void populate(QStringList urls, int count) {
    total = count;
    for (auto old : links) {
      old->hide();
      old->deleteLater();
    }
    links.clear();
    for (const auto &url : urls) {
      auto link = new BookmarkLink(url, this);
      link->hide();
      links << link;
    }
    arrange();
  }
  void resizeEvent(QResizeEvent *) override { arrange(); }
  void arrange() {
    constexpr int w = 32;
    all->setGeometry(8, 3, w, 28);
    int x = w + 21;
    shown = 0;
    for (auto link : links)
      link->hide();
    for (auto link : links) {
      int reserve =
          shown + 1 < total
              ? more->fontMetrics().horizontalAdvance(QString::number(total)) +
                    44
              : 0;
      if (x + link->width() + reserve > width() - 8)
        break;
      link->move(x, 3);
      link->show();
      x += link->width() + 2;
      ++shown;
    }
    int hidden = qMax(0, total - shown);
    more->setVisible(hidden > 0);
    if (hidden) {
      auto label = QString::number(hidden);
      int mw = more->fontMetrics().horizontalAdvance(label) + 36;
      more->setText(label);
      more->setToolTip(QString("%1 more bookmarks").arg(hidden));
      more->setGeometry(width() - 8 - mw, 3, mw, 28);
    }
    hint->setGeometry(x + 3, 3, qMax(0, width() - x - 8), 28);
    hint->setVisible(!total && hint->width() >= hint->sizeHint().width());
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setPen(QColor(192, 214, 238, 50));
    int x = all->geometry().right() + 5;
    p.drawLine(x, 8, x, 25);
  }
};
static BookmarksBar *marksBar = nullptr;
static QAction *showMarks = nullptr;
static void syncMarks() {
  if (!marksBar || !showMarks)
    return;
  bool on = number("marksBar", 1);
  QSignalBlocker lock(showMarks);
  showMarks->setChecked(on);
  marksBar->setVisible(on);
}