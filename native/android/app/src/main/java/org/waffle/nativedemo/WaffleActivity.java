package org.waffle.nativedemo;

import android.content.Context;
import android.content.pm.ApplicationInfo;
import android.util.Log;
import java.io.File;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/** SDL 3.4.20 activity shell. Native entry is SDL_main in libmain.so. */
public class WaffleActivity extends SDLActivity {
    private boolean debugBuild() {
        return (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
    }

    @Override
    protected void main() {
        if (debugBuild() && getIntent().getBooleanExtra("waffle_smoke", false)) {
            File capture = new File(getCacheDir(), "connected-smoke-" + System.nanoTime());
            String[] arguments = {"--smoke", "--seed", "42", "--capture", capture.getAbsolutePath()};
            int status = nativeRunMain(getMainSharedObject(), getMainFunction(), arguments);
            Log.i("WaffleSmoke", "Connected smoke exit=" + status + " capture=" + capture.getAbsolutePath());
            return;
        }
        super.main();
    }

    @Override
    protected String[] getArguments() {
        if (debugBuild()) {
            if (getIntent().getBooleanExtra("waffle_input_latency", false)) {
                File directory = new File(getFilesDir(), "n06b");
                return new String[]{"--input-latency", new File(directory, "fixture.json").getAbsolutePath(),
                    new File(directory, "native.json").getAbsolutePath()};
            }
            int frames = getIntent().getIntExtra("waffle_bench", 0);
            if (frames > 0) {
                return new String[]{"--bench", Integer.toString(frames), "--long-benchmark"};
            }
        }
        return super.getArguments();
    }

    @Override
    protected void onResume() {
        super.onResume();
        DevHooks.onResume(this);
    }

    @Override
    protected SDLSurface createSDLSurface(Context context) {
        return new WaffleSurface(context);
    }
}
