#pragma once
static QPainterPath facet(QRectF r, qreal cut = 7) {
  cut = qMin(cut, qMin(r.width(), r.height()) / 2);
  QPainterPath path;
  path.moveTo(r.topLeft());
  path.lineTo(r.topRight() - QPointF(cut, 0));
  path.lineTo(r.topRight() + QPointF(0, cut));
  path.lineTo(r.bottomRight());
  path.lineTo(r.bottomLeft() + QPointF(cut, 0));
  path.lineTo(r.bottomLeft() - QPointF(0, cut));
  path.closeSubpath();
  return path;
}
static QColor ember() {
  auto v = win->property("ink").toString();
  return QColor(v.isEmpty() ? "#ff985e" : v);
}
static void edge(QWidget *w, int cut) {
  w->setMask(QRegion(facet(QRectF(0, 0, w->width(), w->height()), cut)
                         .toFillPolygon()
                         .toPolygon()));
}
static void frost(QPainter &p, QWidget *widget);
static void glass(QPainter &p, QRectF r, bool hot, bool focus, bool down,
                  int cut = 8) {
  p.save();
  p.setRenderHint(QPainter::Antialiasing);
  auto path = facet(r.adjusted(.65, .65, -.65, -.65), cut);
  QLinearGradient film(r.topLeft(), r.bottomLeft());
  film.setColorAt(0, QColor(232, 244, 255, down ? 14 : hot ? 40 : 17));
  film.setColorAt(.55, QColor(181, 212, 243, hot ? 32 : 12));
  film.setColorAt(1, QColor(133, 180, 221, hot ? 41 : 22));
  p.fillPath(path, film);
  QLinearGradient rim(r.topLeft(), r.bottomRight());
  rim.setColorAt(0, QColor(237, 249, 255, hot ? 155 : 83));
  rim.setColorAt(.34, QColor(213, 234, 255, 45));
  rim.setColorAt(.74, QColor(210, 234, 253, 27));
  rim.setColorAt(1, QColor(247, 224, 200, hot ? 169 : 91));
  p.setPen(QPen(focus ? QBrush(ember().lighter(118)) : QBrush(rim), 1));
  p.setBrush(Qt::NoBrush);
  p.drawPath(path);
  p.restore();
}
class Field : public QLineEdit {
public:
  void resizeEvent(QResizeEvent *e) override {
    QLineEdit::resizeEvent(e);
    if (objectName() == "address-bar")
      setPlaceholderText(width() < 320 ? "Search or URL" : "Search or enter an address");
    edge(this, objectName() == "quick" ? 11 : 7);
  }
  void paintEvent(QPaintEvent *e) override {
    {
      QPainter p(this);
      if (objectName() == "quick")
        frost(p, this);
      if (objectName() == "address-bar") {
        auto path = facet(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 7);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillPath(path, QColor(hasFocus()     ? "#243446"
                                : underMouse() ? "#202f3f"
                                               : "#192634"));
        p.setPen(QPen(hasFocus() ? ember() : QColor(202, 225, 250, 10), 1));
        p.drawPath(path);
      } else
        glass(p, rect(), underMouse(), hasFocus(), false,
              objectName() == "quick" ? 11 : 7);
    }
    QLineEdit::paintEvent(e);
    if (objectName() == "quick") {
      QPainter p(this);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(QPen(QColor("#e8eef4"), 1.6, Qt::SolidLine, Qt::RoundCap));
      p.translate(16, height() / 2. - 9);
      p.drawEllipse(0, 0, 13, 13);
      p.drawLine(11, 11, 17, 17);
    }
  }
};
class DeckBar : public QTabBar {
public:
  DeckBar() {
    setMouseTracking(true);
    setAttribute(Qt::WA_Hover);
    setExpanding(false);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < count(); ++i) {
      auto r = tabRect(i).adjusted(5, 0, -1, -3);
      if (!r.intersects(rect()))
        continue;
      bool active = i == currentIndex();
      bool hot = underMouse() && r.contains(mapFromGlobal(QCursor::pos()));
      if (active || hot)
        p.fillPath(facet(r, 7), QColor(active ? "#223041" : "#192635"));
      if (active) {
        p.fillRect(r.left() + 9, r.bottom() - 1, r.width() - 18, 2, ember());
        if (hasFocus()) {
          p.setPen(QPen(ember(), 1));
          p.drawPath(facet(QRectF(r).adjusted(.5, .5, -.5, -.5), 7));
        }
      }
      p.save();
      p.setClipRect(r);
      int x = r.left() + 11;
      if (auto sound = tabButton(i, QTabBar::LeftSide))
        x = qMax(x, sound->geometry().right() + 6);
      if (!tabIcon(i).isNull() && r.width() > 80) {
        tabIcon(i).paint(&p, QRect(x, r.center().y() - 8, 17, 17));
        x += 24;
      }
      auto t = QRect(x, r.y(), qMax(0, r.right() - x - 34), r.height());
      p.setPen(QColor(active ? "#fff5ea" : "#c4cbd3"));
      p.drawText(t, Qt::AlignVCenter | Qt::AlignLeft,
                 fontMetrics().elidedText(tabText(i).replace("&&", "&"),
                                          Qt::ElideRight, t.width()));
      p.restore();
    }
  }
};
class Deck : public QTabWidget {
public:
  Deck() { setTabBar(new DeckBar); }
};
class FacetButton : public QPushButton {
public:
  using QPushButton::QPushButton;
  void resizeEvent(QResizeEvent *e) override {
    QPushButton::resizeEvent(e);
    if (objectName() != "section")
      edge(this, 7);
  }
};