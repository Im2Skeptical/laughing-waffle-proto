#pragma once

namespace waffle::connected {
class Session;
class Shell;
void pollAndroidCase(Session& session, Shell& shell);
bool openAndroidBuilds();
}
