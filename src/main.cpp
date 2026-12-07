// sf3tsoereborn - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "sf3tsoereborn_app.h"

int Sf3tsoerebornMain(Sf3tsoerebornApp& app, const rex::CLIArgList& args) {
  if (app.Init(args)) {
    for (int frame = 0; frame < 3 && app.RunFrame(); ++frame) {}
    if (app.LaunchTitle()) {
      app.Run();
    }
  }
  return app.Shutdown();
}

REX_TITLE_APP_MAIN(Sf3tsoerebornApp, Sf3tsoerebornMain)
