#pragma once

namespace gbva
{
// "gbva [files...]" opens the GUI; "gbva render ..." and "gbva batch config.json" write images.
int RunCommandLine(int argc, char** argv);
}
