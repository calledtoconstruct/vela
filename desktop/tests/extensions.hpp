if (qEnvironmentVariableIsSet("VELA_EXT_PHASE")) {
  const int phase = qEnvironmentVariableIntValue("VELA_EXT_PHASE");
  auto check = [](bool pass, const char *msg) {
    if (!pass)
      qFatal("FAIL %s", msg);
    qInfo() << "PASS" << msg;
  };
  QTimer::singleShot(900, &w, [=, &w] {
    using namespace addons;
    auto m = profile->extensionManager();
    auto entries = m->extensions();
    for (auto ext : entries)
      qInfo() << ext.name() << ext.isInstalled() << ext.path();
    entries.removeIf([](auto e) { return !e.name().contains("Reading list"); });
    qInfo() << "phase" << phase << entries.size();
    if (phase == 6) {
      event(8, 0,
            QString("http://127.0.0.1:%1/vela-tab-probe")
                .arg(qEnvironmentVariableIntValue("VELA_TAB_PORT"))
                .toUtf8());
      sessionPath = QDir::homePath() + "/limited";
      QObject::connect(
          m, &QWebEngineExtensionManager::loadFinished, win, [=](Info ext) {
            if (ext.name() != "Limited fixture")
              return;
            QTimer::singleShot(650, win, [=] {
              auto v = popup(find(ext.id()));
              check(v, "unprivileged popup");
              QTimer::singleShot(800, win, [=] {
                check(v->title() == "redacted",
                      "popup without tabs permission sees no URLs or titles");
                qApp->exit(0);
              });
            });
          });
      m->loadExtension(sessionPath);
      return;
    }
    if (phase == 0) {
      auto source =
          candidates(QDir::homePath() + "/.config/BraveSoftware/Brave-Browser");
      check(source.size() == 1 && source.first().endsWith("2.0_0"),
            "Brave latest version");
      check(candidates(QDir::homePath() + "/.config/chromium").size() == 1,
            "Chromium profile");
      check(!stage(QDir::homePath() + "/bad"), "linked package rejected");
      check(stage(source.first()), "isolated copy");
      QObject::connect(
          m, &QWebEngineExtensionManager::installFinished, &w, [=](Info e) {
            qInfo() << e.error() << e.isLoaded() << e.isInstalled()
                    << e.isEnabled();
            check(e.isInstalled() && !e.isEnabled(), "installed disabled");
            QTimer::singleShot(500, win, [=] {
              auto current = find(e.id());
              check(current.isLoaded(), "installed loaded");
              enable(current, true);
              check(find(e.id()).isEnabled(), "manual enable");
              QTimer::singleShot(600, win, [] { qApp->exit(0); });
            });
          });
      m->installExtension(pending->path());
      return;
    }
    if (phase == 3 || phase == 5) {
      check(entries.isEmpty(),
            phase == 3 ? "private isolation" : "removal persisted");
      qApp->exit(0);
      return;
    }
    check(entries.size() == 1, "installed after restart");
    auto e = entries.first();
    qInfo() << e.isEnabled() << e.isInstalled() << e.isLoaded()
            << e.actionPopupUrl().scheme();
    if (phase == 4) {
      check(!e.isEnabled(), "disable persisted");
      QObject::connect(m, &QWebEngineExtensionManager::uninstallFinished, win,
                       [=](Info result) {
                         check(result.error().isEmpty(), "uninstall");
                         QTimer::singleShot(300, win, [] { qApp->exit(0); });
                       });
      m->uninstallExtension(e);
      return;
    }
    check(e.isEnabled(), "enable persisted");
    event(8, 0,
          QString("http://127.0.0.1:%1/vela-tab-probe")
              .arg(qEnvironmentVariableIntValue("VELA_TAB_PORT"))
              .toUtf8());
    auto hidden = vela_tabs::snapshot(false);
    check(hidden.size() == 2 && !hidden.last().toObject().contains("url") &&
              !hidden.last().toObject().contains("title"),
          "no tabs permission: omit sensitive fields");
    QTimer::singleShot(350, win, [] {
      panel->grab().save("addons.png");
      panel->accept();
    });
    addons::show();
    QTest::qWait(700);
    auto v = popup(e);
    check(v, "extension popup");
    auto waitForSignal = [&](QString field) {
      auto state = std::make_shared<QString>();
      for (int n = 0; n < 70 && *state != "yes"; ++n) {
        v->page()->runJavaScript(
            "document.documentElement.dataset." + field + "",
            [state](QVariant s) { *state = s.toString(); });
        QTest::qWait(40);
        if (state->startsWith("error:")) {
          qInfo() << *state;
          break;
        }
      }
      return *state == "yes";
    };
    check(waitForSignal("zoomReady"), "zoom listener ready");
    view()->setZoomFactor(1.25);
    check(waitForSignal("zoomReset"), "zoom listener removed");
    siteZoom::change(0);
    check(waitForSignal("moveReady"), "move listener ready");
    const int from = tabs->currentIndex();
    tabs->tabBar()->moveTab(from, 1 - from);
    check(waitForSignal("moveBack"), "move listener removed");
    tabs->tabBar()->moveTab(1 - from, from);
    view()->setProperty("group", "Fixture");
    check(waitForSignal("groupOn"), "group change and query by numeric ID");
    view()->setProperty("group", QString());
    check(waitForSignal("groupOff"), "ungroup event and filter");
    view()->page()->setAudioMuted(true);
    check(waitForSignal("muteOn"), "mute event and muted tab query");
    view()->page()->setAudioMuted(false);
    check(waitForSignal("muteOff"), "unmute event clears query");
    auto target = view();
    tabs->setCurrentIndex(1 - from);
    QTest::qWait(100);
    target->page()->setLifecycleState(QWebEnginePage::LifecycleState::Frozen);
    check(waitForSignal("frozenOn"),
          "frozen event and query distinguish discard");
    tabs->setCurrentIndex(from);
    check(waitForSignal("frozenOff"), "activation clears frozen state");
    QTimer::singleShot(2200, win, [=] {
      v->page()->runJavaScript(
          "document.documentElement.dataset.result", [=](QVariant data) {
            qInfo() << "Parity" << data.toString();
            auto result =
                QJsonDocument::fromJson(data.toString().toUtf8()).object();
            check(result.size() == 26, "tab probe returned");
            for (auto value : result)
              check(value.toBool(), "tab probe parity");
          });
      v->page()->runJavaScript("document.title", [=](QVariant t) {
        qInfo() << "Popup result" << t.toString();
        check(t.toString().section('|', 0, 0) ==
                  (phase == 1 ? "stored" : "restored"),
              "popup JavaScript and chrome.storage.local");
        check(t.toString().contains("|pong"), "service worker messaging");
        tabs->setCurrentIndex(0);
        v->page()->runJavaScript(
            "chrome.tabs.query({active:true},rows=>document.title='selected:'+"
            "rows[0].index);void 0");
        QTimer::singleShot(500, win, [=] {
          check(v->title() == "selected:0", "live tab switch");
          v->page()->runJavaScript(
              "document.documentElement.dataset.activated",
              [=](QVariant activated) {
                check(activated.toInt() == id() && id() > 0,
                      "live onActivated event");
                setPinned(tabs->currentWidget(), true);
                QTimer::singleShot(400, win, [=] {
                  v->page()->runJavaScript(
                      "document.documentElement.dataset.pinCheck",
                      [=](QVariant result) {
                        check(result.toString() == "true",
                              "popup pinned query and onUpdated without tab "
                              "move");
                        setPinned(tabs->currentWidget(), false);
                      });
                });
                auto opts = popup(e, true);
                check(opts, "options_ui route");
                QTimer::singleShot(850, win, [=] {
                  check(opts->title() == "Extension preferences",
                        "options page loaded");
                  event(8, 0,
                        QString("http://127.0.0.1:%1/event")
                            .arg(qEnvironmentVariableIntValue("VELA_TAB_PORT"))
                            .toUtf8());
                  auto fresh = id();
                  QTimer::singleShot(650, win, [=] {
                    check(tabs->count() == 3, "third tab opened");
                    auto page = view();
                    check(page, "third page");
                    page->page()->runJavaScript(
                        "document.title='Changed title'");
                    QTimer::singleShot(300, win, [=] {
                      event(2, fresh, "");
                      QTimer::singleShot(500, win, [=] {
                        v->page()->runJavaScript(
                            "['onCreated','onUpdated','onRemoved','"
                            "onHighlighted'].filter(key=>document."
                            "documentElement.dataset[key]==='yes').join(',')",
                            [=](QVariant events) {
                              qInfo() << "Observed" << events;
                              check(events.toString() ==
                                        "onCreated,onUpdated,onRemoved,"
                                        "onHighlighted",
                                    "tab creation, updates, removal and "
                                    "highlighting");
                              if (phase == 2)
                                enable(e, false);
                              QTimer::singleShot(350, win,
                                                 [] { qApp->exit(0); });
                            });
                      });
                    });
                  });
                });
              });
        });
      });
    });
  });
}