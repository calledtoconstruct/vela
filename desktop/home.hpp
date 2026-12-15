#pragma once
extern "C" const unsigned char *icon_bytes(size_t *);
static QIcon sail() {
  static const auto mark = []() {
    size_t n = 0;
    auto bytes = icon_bytes(&n);
    QPixmap img;
    img.loadFromData(bytes, n, "PNG");
    QIcon icon;
    for (auto sz : {16, 20, 24, 32, 48, 64, 96, 128, 256})
      icon.addPixmap(img.scaledToWidth(sz, Qt::SmoothTransformation));
    return icon;
  }();
  return mark;
}
static void frost(QPainter &p, QWidget *w) {
  auto canvas = w->parentWidget()->parentWidget();
  if (!canvas || canvas->objectName() != "coast")
    return;
  p.save();
  p.setRenderHint(QPainter::Antialiasing);
  p.setClipPath(facet(QRectF(w->rect()), w->objectName() == "quick" ? 11 : 8));
  p.fillRect(w->rect(),
             QColor(4, 13, 24, w->objectName() == "quick" ? 159 : 114));
  p.restore();
}
extern "C" const unsigned char *coast_bytes(size_t *);
class Coast : public QWidget {
  bool stacked() const {
    return width() < 800 && (height() >= 490 || (touchMode && width() < 600));
  }

public:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    static const QPixmap art = [] {
      size_t n = 0;
      auto bytes = coast_bytes(&n);
      QPixmap img;
      img.loadFromData(bytes, n, "WEBP");
      return img;
    }();
    p.fillRect(rect(), QColor("#161616"));
    if (art.isNull())
      return;
    const bool stack = stacked();
    // Keep the lantern in frame and the skyline clear of the search panel.
    const double scale = qMax(width() / double(art.width()),
                              height() * (stack ? .75 : 1.) / art.height());
    const double w = art.width() * scale, h = art.height() * scale;
    const double x = qBound(width() - w, width() * (stack ? .76 : .83) - .834 * w, 0.);
    const double y = qBound(qMin(0., height() - h), height() * .17 - .17 * h, 0.);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(QRectF(x, y, w, h), art, art.rect());
    QLinearGradient shade(0, 0, stack ? 0 : width(), stack ? height() : 0);
    shade.setColorAt(0, QColor(22, 22, 22, stack ? 0 : 140));
    shade.setColorAt(stack ? .42 : .41, QColor(22, 22, 22, stack ? 0 : 168));
    shade.setColorAt(stack ? .72 : .60, QColor(22, 22, 22, stack ? 255 : 0));
    p.fillRect(rect(), shade);
  }
  void resizeEvent(QResizeEvent *) override { reflow(); }
  void reflow() {
    const int margin =
        stacked() ? qMax(18, (width() - 500) / 2) : qMax(16, width() / 14);
    auto l = static_cast<QVBoxLayout *>(layout());
    l->setContentsMargins(margin, 16, stacked() ? margin : 16, 16);
    l->setStretch(0, stacked() ? 9 : 4);
    l->setStretch(2, stacked() ? 1 : 5);
    auto panel = findChild<QWidget *>("landing");
    if (auto day = findChild<QLabel *>("dayLabel"))
      day->setVisible(width() >= 455 || !profile->isOffTheRecord());
    panel->setMaximumWidth(stacked() ? 500 : qMin(514, width() * 46 / 100));
  }
};
static void refreshLanding(QWidget *art) {
  if (auto c = dynamic_cast<Coast *>(art))
    c->reflow();
}
class Command : public QPushButton {
public:
  int glyph;
  QString keys;
  Command(QString name, QString shortcut, int n) : glyph(n), keys(shortcut) {
    setAccessibleName(name);
    setAccessibleDescription(keys);
    setToolTip(name + "   " + keys);
    setAttribute(Qt::WA_Hover);
    setObjectName("command");
    setCursor(Qt::PointingHandCursor);
    setStyleSheet("QPushButton#command{min-height:66px;max-height:66px;border:"
                  "0;background:transparent}");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    bool hot = underMouse() || hasFocus();
    if (hot || isDown())
      glass(p, rect(), hot, hasFocus(), isDown(), glyph == 4 ? 6 : 9);
    p.setPen(
        QPen(hot ? QColor(win->property("ink").toString()) : QColor("#e8eff6"),
             1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.save();
    p.translate(width() / 2. - 10, glyph == 4 ? height() / 2. - 10 : 11);
    p.setBrush(Qt::NoBrush);
    switch (glyph) {
    case 0:
      p.drawRoundedRect(2, 5, 13, 13, 2, 2);
      p.drawPolyline(QPolygon{{6, 2}, {18, 2}, {18, 14}});
      break;
    case 1:
      p.drawPolygon(QPolygon{{4, 2}, {16, 2}, {16, 18}, {10, 14}, {4, 18}});
      break;
    case 2:
      p.drawEllipse(2, 2, 16, 16);
      p.drawPolyline(QPolygon{{10, 5}, {10, 10}, {14, 12}});
      break;
    case 3:
      p.drawRoundedRect(1, 3, 18, 14, 2, 2);
      p.drawLine(8, 3, 8, 17);
      p.drawLine(8, 10, 19, 10);
      break;
    case 4:
      for (int j = 0; j < 3; j++) {
        int x = j == 1 ? 13 : 7, y = 4 + j * 6;
        p.drawLine(2, y, x - 2, y);
        p.drawLine(x + 2, y, 18, y);
        p.drawEllipse(QPointF(x, y), 2, 2);
      }
      break;
    case 5:
      p.drawArc(3, 3, 14, 14, 170 * 16, -285 * 16);
      p.drawPolyline(QPolygon{{2, 4}, {3, 10}, {8, 8}});
      break;
    }
    p.restore();
    p.setPen(QColor("#f0f3f5"));
    QFont f(number("face", 0) ? "Schibsted Grotesk" : "Adwaita Sans");
    f.setWeight(QFont::Medium);
    f.setPixelSize(qBound(11, number("size", 14) - 2, 15));
    p.setFont(f);
    if (glyph == 4)
      return;
    auto words = QStringList{"Tabs",      "Bookmarks", "History",
                             "Workspace", "Settings",  "Reopen tab"};
    if (touchMode && width() < 90) {
      words[1] = "Saved";
      words[3] = "Space";
    }
    auto text = words.value(glyph);
    p.drawText(rect().adjusted(1, 32, -1, -5), Qt::AlignCenter,
               p.fontMetrics().elidedText(text, Qt::ElideRight, width() - 5));
  }
};
static QWidget *home(int n) {
  auto scroll = new QScrollArea;
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidgetResizable(true);
  scroll->setProperty("id", n);
  scroll->setAccessibleName("New tab");
  auto canvas = new Coast;
  canvas->setObjectName("coast");
  scroll->setWidget(canvas);
  auto outer = new QVBoxLayout(canvas);
  outer->setSpacing(0);
  outer->addStretch(4);
  auto panel = new QWidget;
  panel->setObjectName("landing");
  panel->setStyleSheet("QWidget#landing,QLabel{background:transparent}");
  outer->addWidget(panel);
  outer->addStretch(5);
  auto col = new QVBoxLayout(panel);
  col->setContentsMargins(0, 0, 0, 0);
  col->setSpacing(0);
  bool priv = profile->isOffTheRecord() &&
              !(testMode && qEnvironmentVariableIsSet("VELA_DAY_QA"));
  auto top = new QHBoxLayout;

  auto title = new QLabel("Vela");
  title->setStyleSheet("font:46px 'Gloock';color:#fff3df");
  top->addWidget(title);
  top->addStretch();
  auto date =
      new QLabel(priv ? "Private browsing"
                      : QLocale(QLocale::English)
                            .toString(QDate::currentDate(), "ddd, d MMM"));
  date->setStyleSheet("font:11px 'Martian Mono';color:#d4d8de");
  top->addWidget(date, 0, Qt::AlignVCenter);
  date->setObjectName("dayLabel");
  top->setContentsMargins(0, 0, 0, 0);
  col->addLayout(top);
  col->addSpacing(16);
  auto input = new Field;
  input->setObjectName("quick");
  input->setAccessibleName("Search the web");
  input->setPlaceholderText("Search " + engines.value(selected) +
                            " or enter a URL");
  input->setMinimumHeight(48);
  // Reserve the trailing edge for submission; Escape clears the query.
  auto clearQuery = new QShortcut(QKeySequence(Qt::Key_Escape), input);
  clearQuery->setContext(Qt::WidgetShortcut);
  QObject::connect(clearQuery, &QShortcut::activated, input, &QLineEdit::clear);
  input->setTextMargins(32, 0, 38, 0);
  auto clear = new Tool("clear-query", input);
  clear->setAccessibleName("Clear query");
  clear->setToolTip("Clear query (Esc)");
  clear->hide();
  QObject::connect(clear, &QPushButton::clicked, input, [input] {
    input->clear();
    input->setFocus();
  });
  auto go = new Tool("next", input);
  go->setAccessibleName("Submit search or address");
  go->setToolTip("Search or open address (Enter)");
  go->setEnabled(false);
  auto actions = new QHBoxLayout(input);
  actions->setContentsMargins(0, 0, 8, 0);
  actions->addStretch();
  actions->setSpacing(0);
  actions->addWidget(clear);
  actions->addWidget(go);
  QObject::connect(input, &QLineEdit::textChanged, go, [input, clear, go](const QString &text) {
    clear->setVisible(!text.isEmpty());
    input->setTextMargins(32, 0, text.isEmpty() ? 38 : 70, 0);
    go->setEnabled(!text.trimmed().isEmpty());
  });
  auto submit = [input, n] {
    if (!input->text().trimmed().isEmpty())
      post(3, n, input->text());
  };
  QObject::connect(input, &QLineEdit::returnPressed, input, submit);
  QObject::connect(go, &QPushButton::clicked, input, submit);
  col->addWidget(input);
  col->addSpacing(14);
  auto grid = new QGridLayout;
  grid->setSpacing(2);
  for (int j = 0; j < (priv ? 2 : 4); ++j)
    grid->setColumnStretch(j, 1);
  col->addLayout(grid);
  int count = 0;
  auto add = [&](QString label, QString keys, int glyph, auto fn) {
    auto row = new Command(label, keys, glyph);
    if (glyph == 4) {
      row->setStyleSheet("QPushButton#command{min-height:34px;max-height:34px;"
                         "border:0;background:transparent}");
      row->setFixedWidth(36);
      top->addSpacing(10);
      top->addWidget(row);
    } else {
      grid->addWidget(row, 0, count);
      ++count;
    }
    QObject::connect(row, &QPushButton::clicked, row, fn);
  };
  add("Jump to a tab", "Ctrl  K", 0, [] { post(13, 0); });
  if (!priv) {
    add("Bookmarks", "Ctrl  Shift  O", 1, [] { post(6, 0); });
    add("History", "Ctrl  H", 2, [] { post(7, 0); });
    add("Open saved workspace", "Ctrl  Shift  U", 3, [] { post(12, 0); });
  } else
    add("Reopen closed tab", "Ctrl  Shift  T", 5, [] { post(10, 0); });
  add("Settings", "Ctrl  ,", 4, [] { preferences(); });
  canvas->reflow();
  return scroll;
}