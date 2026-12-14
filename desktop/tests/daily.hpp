if (qEnvironmentVariableIsSet("VELA_DAILY")) {
  const auto phase = qEnvironmentVariableIntValue("VELA_DAILY");
  auto check = [](bool pass, const char *what) {
    if (!pass)
      qFatal("FAIL %s", what);
    qInfo() << "PASS" << what;
  };
  const auto root = QString("http://127.0.0.1:%1")
                        .arg(qEnvironmentVariableIntValue("VELA_DAILY_PORT"));
  QTimer::singleShot(500, &w, [=, &w] {
    using namespace daily;
    if (phase == 0) {
      event(3, id(), (root + "/first").toUtf8());
      tabs->currentWidget()->setProperty("group", "Research");
      event(8, 0, (root + "/second").toUtf8());
      tabs->setCurrentIndex(0);
      QTimer::singleShot(1200, win, [=] {
        check(tabs->count() == 2 && view()->title() == "First",
              "two pages ready");
        QFile ready("crash-ready");
        ready.open(QIODevice::WriteOnly);
      });
      return;
    }
    if (phase == 1) {
      check(priv && !timer && !waiting, "no private recovery writer");
      event(3, id(), (root + "/private").toUtf8());
      QTimer::singleShot(700, win, [] { qApp->quit(); });
      return;
    }
    if (phase == 3) {
      check(!waiting && previousSession->isEnabled(),
            "clean exit offers manual restore");
      previousSession->trigger();
      QTest::qWait(750);
      check(tabs->count() == 3, "manual restore");
      check(tabs->widget(0)->property("pinned").toBool() &&
                tabUrl(0) == root + "/second" && tabs->currentIndex() == 0,
            "pin survives session and lazy activation");
      prefs["recovery"] = 0;
      recoverySetting();
      QFile file(sessionFile());
      check(file.open(QIODevice::ReadOnly) &&
                QJsonDocument::fromJson(file.readAll())
                    .object()["pages"]
                    .toArray()
                    .isEmpty(),
            "turning recovery off clears saved URLs");
      qApp->quit();
      return;
    }
    check(waiting && tabs->count() == 1, "crash recovery waits for consent");
    auto click = [](QWidget *parent, QString label) {
      for (auto t : parent->findChildren<QPushButton *>())
        if (t->text() == label) {
          t->click();
          return;
        }
      qFatal("Button missing");
    };
    click(win, "Restore tabs");
    QTest::qWait(950);
    check(tabs->count() == 3 && view()->title() == "First" &&
              view()->property("group") == "Research" &&
              tabUrl(2) == root + "/second",
          "restore order, group and active page");
    check(!qobject_cast<QWebEngineView *>(tabs->widget(2)) &&
              vela_tabs::snapshot(true).last().toObject()["discarded"].toBool(),
          "no engine for inactive restored tab");
    check(!webPage(QUrl("file:///tmp/x")) &&
              !webPage(QUrl("https://user@example.com")),
          "reject non-web or credential URLs");
    check(!sameOrigin(QUrl("https://a.test"), QUrl("https://b.test")) &&
              !sameOrigin(QUrl("http://example.org"),
                          QUrl("http://example.org")) &&
              sameOrigin(QUrl("https://a.test"), QUrl("https://a.test/path")),
          "permission origin rules");
    view()->page()->runJavaScript(
        "document.title='pending';navigator.geolocation.getCurrentPosition(()=>"
        "document.title='allowed',e=>document.title='blocked:'+e.code)");
    QTest::qWait(600);
    auto prompt =
        qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
    check(prompt && prompt->defaultButton()->text() == "Block",
          "location asks, defaults to block");
    prompt->defaultButton()->click();
    QTest::qWait(400);
    check(view()->title() == "blocked:1", "site observes permission denied");
    QTest::keyClick(&w, Qt::Key_M, Qt::ControlModifier);
    check(view()->page()->isAudioMuted(), "mute active tab");
    auto mutedPage = view();
    QTest::keyClick(&w, Qt::Key_9, Qt::ControlModifier);
    QTest::qWait(550);
    check(view() && view()->title() == "Second",
          "lazy tab loads after selection");
    check(tabs->currentIndex() == 2 && !view()->page()->isAudioMuted(),
          "jump to last tab");
    auto sound =
        tabs->tabBar()->tabButton(tabs->indexOf(mutedPage), QTabBar::LeftSide);
    check(sound && sound->accessibleName() == "Unmute tab",
          "muted background tab exposes button");
    auto foreground = id();
    QTest::mouseClick(sound, Qt::LeftButton);
    QTest::qWait(100);
    check(id() == foreground && !mutedPage->page()->isAudioMuted(),
          "unmute background without switching");
    QTest::keyClick(&w, Qt::Key_2, Qt::ControlModifier);
    check(tabs->currentIndex() == 1, "jump to numbered tab");
    auto otherZoom = qobject_cast<QWebEngineView *>(tabs->widget(2));
    prefs["zoom"] = 125;
    syncLook(false, true);
    QTest::keyClick(&w, Qt::Key_Equal, Qt::ControlModifier);
    QTest::qWait(100);
    check(qRound(view()->zoomFactor() * 100) == 150 &&
              qRound(otherZoom->zoomFactor() * 100) == 150,
          "same origin zoom shared across tabs");
    prefs["zoom"] = 90;
    syncLook(false, true);
    check(qRound(view()->zoomFactor() * 100) == 150,
          "default zoom preserves site override");
    QTest::keyClick(&w, Qt::Key_0, Qt::ControlModifier);
    QTest::qWait(100);
    check(qRound(view()->zoomFactor() * 100) == 90 &&
              qRound(otherZoom->zoomFactor() * 100) == 90,
          "reset zoom follows nonstandard default");
    prefs["zoom"] = 100;
    syncLook(false, true);
    siteZoom::change(1);
    siteZoom::clear();
    siteZoom::load();
    check(siteZoom::levels.isEmpty() &&
              qRound(view()->zoomFactor() * 100) == 100,
          "clear site zoom removes saved exceptions");
    prefs["sleep"] = 1;
    sleepSetting();
    auto background = qobject_cast<QWebEngineView *>(tabs->widget(2))->page();
    QTest::qWait(660);
    tabs->setCurrentIndex(2);
    tabs->setCurrentIndex(1);
    QTest::qWait(480);
    auto idle = background->findChildren<QTimer *>("velaIdle");
    check(idle.size() == 1 && idle.first()->isActive() &&
              background->lifecycleState() ==
                  QWebEnginePage::LifecycleState::Active,
          "return cancels old sleep deadline");
    QTest::qWait(760);
    check(!idle.first()->isActive(), "new sleep deadline elapsed");
    qInfo() << "Idle state" << background->lifecycleState()
            << background->recommendedState();
    prefs["sleep"] = 0;
    sleepSetting();
    check(background->lifecycleState() ==
              QWebEnginePage::LifecycleState::Active,
          "disabling sleep wakes tabs");
    QTimer::singleShot(350, win, [] {
      auto dlg = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
      if (!dlg)
        qFatal("PDF dialog missing");
      auto edit = dlg->findChild<QLineEdit *>("fileNameEdit");
      if (!edit)
        qFatal("PDF name field missing");
      edit->setText(QDir::current().absoluteFilePath("print.pdf"));
      qInfo() << "saving test file"
              << QFileInfo(dlg->selectedFiles().first()).fileName();
      static_cast<QDialog *>(dlg)->accept();
    });
    QTest::keyClick(&w, Qt::Key_P, Qt::ControlModifier);
    for (int i = 0; i < 50 && !QFile::exists("print.pdf"); ++i)
      QTest::qWait(100);
    qInfo() << w.statusBar()->currentMessage();
    check(QFileInfo("print.pdf").size() > 500, "PDF exported");
    QTest::keyClick(&w, Qt::Key_J, Qt::ControlModifier);
    check(downloads->isVisible(), "Ctrl+J opens downloads");
    downloads->hide();
    QTimer::singleShot(400, win, [] {
      auto dlg = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
      if (!dlg)
        qFatal("Save As missing");
      dlg->selectFile(QDir::current().absoluteFilePath("payload.bin"));
      static_cast<QDialog *>(dlg)->accept();
    });
    view()->page()->download(QUrl(root + "/download"), "payload.bin");
    QTest::qWait(1100);
    check(items->count() == 1 && downloads->isVisible(),
          "downloads tracks real transfer");
    click(downloads, "Pause");
    QTest::qWait(350);
    check(items->item(0)->text().contains("Paused"), "pause");
    click(downloads, "Resume");
    QTest::qWait(3300);
    check(items->item(0)->text().contains("Complete"), "resume and complete");
    click(downloads, "Clear finished");
    check(!items->count() && QFile::exists("payload.bin"),
          "clearing list preserves file");
    tabs->setCurrentIndex(2);
    downloads->hide();
    w.activateWindow();
    QTest::qWait(300);
    int second = id();
    QTest::keyClick(&w, Qt::Key_Y, Qt::ControlModifier | Qt::ShiftModifier);
    QTest::qWait(100);
    check(tabs->currentIndex() == 0 && id() == second &&
              vela_tabs::snapshot(false).first().toObject()["pinned"].toBool(),
          "pin moves tab to front without changing identity");
    auto pinButton = tabs->tabBar()->tabButton(0, QTabBar::RightSide);
    check(pinButton && pinButton->accessibleName() == "Unpin tab",
          "pinned tab replaces close button");
    tabs->tabBar()->moveTab(2, 0);
    QTest::qWait(100);
    check(tabs->currentIndex() == 0 && id() == second,
          "drag cannot split pinned section");
    QTest::mouseClick(pinButton, Qt::LeftButton);
    QTest::qWait(100);
    check(!tabs->currentWidget()->property("pinned").toBool() &&
              tabs->tabBar()
                      ->tabButton(0, QTabBar::RightSide)
                      ->accessibleName() == "Close tab",
          "unpin restores close button");
    QTest::keyClick(&w, Qt::Key_Y, Qt::ControlModifier | Qt::ShiftModifier);
    QTest::qWait(450);
    qApp->quit();
  });
}