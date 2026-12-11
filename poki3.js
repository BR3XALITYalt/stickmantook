(() => {
  "use strict";

  // Standalone build: the game does not require the Poki host or ad services.
  const noop = () => {};

  window.PokiSDK = {
    init: () => Promise.resolve(),
    initWithVideoHB: () => Promise.resolve(),
    setDebug: noop,
    gameLoadingStart: noop,
    gameLoadingFinished: noop,
    gameInteractive: noop,
    gameplayStart: noop,
    gameplayStop: noop,
    roundStart: noop,
    roundEnd: noop,
    happyTime: noop,
    customEvent: noop,
    setPlayerAge: noop,
    togglePlayerAdvertisingConsent: noop,
    toggleNonPersonalized: noop,
    setConsentString: noop,
    disableProgrammatic: noop,
    muteAd: noop,
    logError: noop,
    sendHighscore: noop,
    setDebugTouchOverlayController: noop,
    commercialBreak: () => Promise.resolve(),
    rewardedBreak: () => Promise.resolve(false),
    getLeaderboard: () => Promise.resolve([]),
    displayAd: noop,
    destroyAd: noop
  };
})();
