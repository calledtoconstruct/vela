if (qEnvironmentVariableIsSet("VELA_FILTER_TEST")) {
  const auto root = QString("http://127.0.0.2:%1")
                        .arg(qEnvironmentVariableIntValue("VELA_FILTER_TEST"));
  QTimer::singleShot(350, &w, [=, &w] {
    auto check = [](bool pass, const char *what) {
      if (!pass)
        qFatal("FAIL %s", what);
      qInfo() << "PASS" << what;
    };
    check(network_rules_ready(), "Brave network engine initialized");
    check(Protection::origin(
              QUrl("https://example.org:443/a?secret=x#private")) ==
              "https://example.org",
          "origin omits path and query");
    auto layout = [&](bool hidden) {
      auto state = std::make_shared<int>(-1);
      view()->page()->runJavaScript(
          R"JS((()=>{const ad=document.querySelector('aside'), article=document.querySelector('article');return article?.offsetHeight>0 && ad ? Number(ad.offsetHeight===0) : -2})())JS",
          [state](const QVariant &v) {
            *state = v.isValid() ? v.toInt() : -2;
          });
      for (int i = 0; i < 100 && *state == -1; ++i)
        QTest::qWait(20);
      check(*state == int(hidden),
            hidden ? "ad space collapsed; article visible"
                   : "paused site retains ad space and article");
    };
    auto toggle = [&](QString label) {
      QTimer::singleShot(200, win, [=] {
        auto panel = QApplication::activeModalWidget();
        if (!panel)
          qFatal("missing site panel");
        for (auto button : panel->findChildren<QPushButton *>())
          if (button->text() == label) {
            button->click();
            return;
          }
        qFatal("site toggle not found");
      });
      QTest::keyClick(&w, Qt::Key_I, Qt::ControlModifier | Qt::AltModifier);
    };
    event(3, id(), (root + "/article").toUtf8());
    for (int j = 0; j < 90 && (!view() || view()->title() != "blocked"); j++)
      QTest::qWait(100);
    check(view() && view()->title() == "blocked" && guard->count(root) == 1,
          "script blocked; unrelated path loads");
    QTest::qWait(400);
    layout(true);
    toggle("Pause on this site");
    QTest::qWait(1000);
    check(view()->title() == "allowed" && guard->paused(root),
          "site exception allows script");
    check(!guard->paused(root + "1") && !guard->paused("https://127.0.0.2"),
          "exception does not cross origins");
    layout(false);
    toggle("Resume on this site");
    QTest::qWait(1000);
    check(view()->title() == "blocked" && guard->count(root) == 2,
          "resuming blocks script again");
    layout(true);
    event(3, id(), (root + "/ads/cbr.js").toUtf8());
    QTest::qWait(650);
    check(view()->url().path() == "/ads/cbr.js" && guard->count(root) == 2,
          "top-level navigation preserved");
    qApp->quit();
  });
}