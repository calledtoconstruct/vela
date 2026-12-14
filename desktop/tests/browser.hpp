if (qEnvironmentVariableIsSet("VELA_FIXTURE")) {
  const QString root = qEnvironmentVariable("VELA_FIXTURE");
  if (!root.startsWith("http://127.0.0.1:"))
    return 76;
  auto require = [](bool pass, const char *msg) {
    if (!pass)
      qFatal("FAIL: %s", msg);
    qInfo() << "PASS" << msg;
  };
#ifdef VELA_KEYRING
  if (qEnvironmentVariableIsSet("VELA_TEST_KEYRING")) {
    extern bool vaultTest();
    require(vaultTest(), "keyring save read remove and origin isolation");
  }
#endif
  const auto corners = facet(QRectF(0, 0, 100, 34), 8);
  require(corners.contains({1, 1}) && corners.contains({99, 33}) &&
              !corners.contains({99, 1}) && !corners.contains({1, 33}),
          "top right and bottom left only");
  auto runAction = [&](QString text) {
    for (auto a : w.actions())
      if (a->text() == text) {
        a->trigger();
        return;
      }
    qFatal("Missing menu action");
  };
  addons::sessionPath = QDir::current().filePath("mv3");
  profile->extensionManager()->loadExtension(QDir::current().filePath("mv3"));
  QTimer::singleShot(650, &w, [=, &w] {
    require(Protection::matches("ad.doubleclick.net.") &&
                !Protection::matches("notdoubleclick.net") &&
                !Protection::matches("doubleclick.net.example"),
            "domain boundary");
    require(marksBar && marksBar->isVisible() && showMarks->isChecked(),
            "bookmarks bar enabled");
    QTest::keyClick(&w, Qt::Key_B, Qt::ControlModifier);
    require(marksBar->isHidden() && !showMarks->isChecked(),
            "Ctrl+B hides bar");
    QTest::keyClick(&w, Qt::Key_B, Qt::ControlModifier | Qt::ShiftModifier);
    require(marksBar->isVisible(), "Ctrl+Shift+B shows bar");
    runAction("Vertical tabs");
    require(sidebar->isVisible() && tabs->tabBar()->isHidden(),
            "vertical tabs");
    QTimer::singleShot(100, &w, [] {
      auto dlg =
          qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
      if (dlg) {
        dlg->setTextValue("Research");
        dlg->accept();
      }
    });
    runAction("Group current tab…");
    require(tabs->currentWidget()->property("group") == "Research",
            "group assignment");
    post(3, id(), root + "/left");
    QTimer::singleShot(1600, &w, [=, &w] {
      require(view() && view()->title() == "Left", "first page");
      QTest::keyClick(&w, Qt::Key_D, Qt::ControlModifier);
      QTest::qWait(100);
      require(marksBar->links.size() == 1 &&
                  marksBar->links.first()->isVisible(),
              "Ctrl+D adds visible bookmark");
      require(guard->hits.load() > 0, "intercept ad request");
      require(tabs->currentWidget()->property("group") == "Research",
              "group retained on navigation");
      require(saveSpace("Desk") &&
                  spaces()["Desk"].toArray().at(0).toObject()["group"] ==
                      "Research",
              "workspace on disk");
      post(8, 0, root + "/right");
      QTimer::singleShot(1200, &w, [=, &w] {
        require(view() && view()->title() == "Right" &&
                    rail->topLevelItemCount() == 2,
                "second group");
        runAction("Split view");
        QTimer::singleShot(1200, &w, [=, &w] {
          require(secondary && secondary->title() == "Left" &&
                      view()->title() == "Right" && secondary->isVisible() &&
                      view()->isVisible(),
                  "two live pages");
          require(view()->mapTo(&w, QPoint()).y() ==
                      secondary->mapTo(&w, QPoint()).y(),
                  "aligned web canvases");
          secondary->setFocus();
          QTest::qWait(100);
          runAction("Find in page");
          auto field = findBar->findChild<QLineEdit *>();
          require(findBar->isVisible() && field && field->hasFocus(),
                  "find field focused in split view");
          QTest::keyClicks(field, "Left");
          QTest::qWait(450);
          require(findBar->findChild<QLabel *>()->text() == "1 of 1",
                  "search targets focused split pane");
          QTest::keyClick(field, Qt::Key_Escape);
          QTest::qWait(100);
          require(findBar->isHidden(), "escape closes find bar");
          w.grab().save("split.png");
          runAction("Split view");
          require(!secondary && tabs->count() == 2,
                  "split closed without losing tabs");
          runAction("Find in page");
          QTest::qWait(200);
          require(findBar->isVisible(), "find reopens on main page");
          rail->setCurrentItem(rail->topLevelItem(0)->child(0));
          require(findBar->isHidden(),
                  "tab switch clears search highlights and bar");
          require(view()->title() == "Left", "vertical navigation");
          runAction("Vertical tabs");
          require(!sidebar->isVisible() && tabs->tabBar()->isVisible(),
                  "horizontal restored");
          QTimer::singleShot(100, &w, [] {
            auto d = QApplication::activeModalWidget();
            if (!d)
              return;
            d->findChild<QListWidget *>()->setCurrentRow(0);
            for (auto t : d->findChildren<QPushButton *>())
              if (t->text() == "Open in new tabs")
                t->click();
          });
          runAction("Workspaces…");
          QTimer::singleShot(850, &w, [=] {
            require(tabs->count() == 3 && view()->title() == "Left" &&
                        view()->property("group") == "Research",
                    "workspace restored");
            view()->page()->runJavaScript(
                "document.documentElement.dataset.vela", [=](QVariant result) {
                  require(result.toString() == "yes",
                          "Manifest V3 content script executed");
                  QTest::mouseClick(marksBar->links.first(), Qt::MiddleButton);
                  QTimer::singleShot(1200, win, [=] {
                    qInfo() << "Tabs" << tabs->count() << view()->title();
                    require(tabs->count() == 4 && view()->title() == "Left",
                            "middle click opens bookmark in new tab");
                    event(5, id(), view()->url().toString().toUtf8());
                    require(marksBar->links.empty(),
                            "remove updates bookmarks bar");
                    qApp->exit(0);
                  });
                });
          });
        });
      });
    });
  });
}