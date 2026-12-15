#pragma once
// Hand-drawn toolbar; Qt retains focus, keyboard and accessibility semantics.
class Tool final : public QPushButton {
  QString shape;

public:
  explicit Tool(QString key, QWidget *owner = nullptr)
      : QPushButton(owner), shape(key) {
    setFixedSize(32, 32);
    setAutoDefault(false);
    setAttribute(Qt::WA_TranslucentBackground);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (isEnabled() && (underMouse() || isDown() || hasFocus()))
      p.fillPath(facet(QRectF(rect()).adjusted(1, 1, -1, -1), 5),
                 QColor(182, 210, 239, isDown() ? 49 : 26));
    p.translate(width() / 2., height() / 2.);
    p.scale(.84, .84);
    p.translate(-12, -12);
    p.setPen(QPen(!isEnabled()   ? QColor("#617081")
                  : hasFocus()   ? ember()
                  : underMouse() ? QColor("#fff7ec")
                                 : QColor("#bdcbd9"),
                  1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    auto line = [&](int a, int b, int c, int d) { p.drawLine(a, b, c, d); };
    if (shape == "extensions") {
      for (int x : {4, 14})
        for (int y : {4, 14})
          p.drawRoundedRect(x, y, 6, 6, 1, 1);
    }
    if (shape == "rail") {
      p.drawRoundedRect(3, 4, 18, 16, 2, 2);
      line(9, 4, 9, 20);
    }
    if (shape == "group") {
      p.drawPolygon(
          QPolygon{{3, 5}, {10, 5}, {12, 8}, {21, 8}, {21, 19}, {3, 19}});
      line(9, 13, 15, 13);
      line(12, 10, 12, 16);
    }
    if (shape == "back" || shape == "next") {
      if (shape == "next") {
        p.translate(24, 0);
        p.scale(-1, 1);
      }
      line(5, 12, 20, 12);
      p.drawPolyline(QPolygon{{11, 5}, {4, 12}, {11, 19}});
    }
    if (shape == "clear-query") {
      line(6, 6, 18, 18);
      line(6, 18, 18, 6);
    }
    if (shape == "reload") {
      p.drawArc(5, 5, 14, 14, 47 * 16, 292 * 16);
      p.drawPolyline(QPolygon{{18, 3}, {18, 8}, {13, 8}});
    }
    if (shape == "go") {
      p.drawPolyline(QPolygon{{19, 6}, {19, 14}, {5, 14}});
      p.drawPolyline(QPolygon{{10, 9}, {5, 14}, {10, 19}});
    }
    if (shape == "add") {
      line(4, 12, 20, 12);
      line(12, 4, 12, 20);
    }
    if (shape == "menu") {
      p.setBrush(p.pen().color());
      p.setPen(Qt::NoPen);
      for (int y : {5, 12, 19})
        p.drawEllipse(QPointF(12, y), 1.6, 1.6);
    }
    if (shape == "pin") {
      p.setPen(QPen(ember(), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawPolygon(
          QPolygon{{8, 4}, {16, 4}, {15, 11}, {18, 14}, {6, 14}, {9, 11}});
      line(12, 14, 12, 20);
    }
    if (shape == "speaker" || shape == "muted") {
      p.drawPolygon(
          QPolygon{{3, 10}, {7, 10}, {12, 6}, {12, 18}, {7, 14}, {3, 14}});
      if (shape == "muted") {
        p.setPen(QPen(ember(), 1.8, Qt::SolidLine, Qt::RoundCap));
        line(16, 10, 20, 14);
        line(20, 10, 16, 14);
      } else {
        p.drawArc(QRectF(11, 8, 7, 8), -55 * 16, 110 * 16);
        p.drawArc(QRectF(10, 5, 11, 14), -55 * 16, 110 * 16);
      }
    }
    if (shape == "close") {
      line(8, 8, 16, 16);
      line(8, 16, 16, 8);
    }
    if (shape == "search") {
      p.drawEllipse(3, 5, 11, 11);
      line(12, 14, 17, 19);
      p.drawPolyline(QPolygon{{16, 8}, {19, 11}, {22, 8}});
    }
  }
};
static Tool *selector;
static QStringList engines;
static int selected = 0;
static void selectEngine() {
  static QPointer<QFrame> visible;
  if (visible && visible->isVisible()) {
    visible->close();
    return;
  }
  class Options : public QFrame {
  public:
    using QFrame::QFrame;
    bool eventFilter(QObject *obj, QEvent *e) override {
      if (e->type() == QEvent::MouseButtonPress) {
        auto w = qobject_cast<QWidget *>(obj);
        if (w && w != selector && w != this && !isAncestorOf(w))
          close();
      }
      if (e->type() == QEvent::WindowDeactivate && obj == win)
        close();
      return false;
    }
  };
  auto panel = new Options(win);
  visible = panel;
  qApp->installEventFilter(panel);
  panel->setAttribute(Qt::WA_DeleteOnClose);
  panel->setObjectName("engines");
  panel->setAccessibleName("Search engine options");
  auto layout = new QVBoxLayout(panel);
  layout->setSpacing(1);
  layout->setContentsMargins(6, 6, 6, 6);
  auto title =
      new QLabel(profile->isOffTheRecord() ? "Search engine · private window"
                                           : "Default search engine");
  title->setStyleSheet(
      "font:11px 'Martian Mono';color:#b4b1ac;padding:10px 12px");
  layout->addWidget(title);
  QPushButton *current = nullptr;
  for (int j = 0; j < engines.size(); j++) {
    auto button = new QPushButton(engines[j]);
    button->setObjectName("provider");
    button->setAccessibleName(engines[j]);
    button->setProperty("active", j == selected);
    if (j == selected)
      button->setAccessibleDescription("Current search engine");
    button->setAutoDefault(false);
    button->setCursor(Qt::PointingHandCursor);
    if (j == selected)
      current = button;
    layout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, panel, [panel, j] {
      panel->close();
      post(14, j);
      bar->setFocus();
    });
    for (auto key : {Qt::Key_Return, Qt::Key_Enter}) {
      auto shortcut = new QShortcut(QKeySequence(key), button);
      shortcut->setContext(Qt::WidgetShortcut);
      QObject::connect(shortcut, &QShortcut::activated, button,
                       &QPushButton::click);
    }
  }
  auto esc = new QShortcut(QKeySequence(Qt::Key_Escape), panel);
  QObject::connect(esc, &QShortcut::activated, panel, &QWidget::close);
  panel->adjustSize();
  const int x =
      qBound(0, selector->mapTo(win, QPoint(0, 0)).x(),
             qMax(0, win->width() - panel->width() - 5));
  const int y = touchMode
                    ? qMax(0, selector->mapTo(win, QPoint(0, 0)).y() -
                                  panel->height() - 4)
                    : selector->mapTo(win, QPoint(0, selector->height() + 4)).y();
  panel->move(x, y);
  panel->raise();
  panel->show();
  if (current)
    current->setFocus();
}