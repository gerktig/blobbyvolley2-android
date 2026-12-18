package org.gerktig.blobbytv;

import org.libsdl.app.SDLActivity;

/** SDL host activity. The native game lives in libblobby.so (last entry = main library). */
public class BlobbyActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "physfs",
            "blobby"
        };
    }
}
