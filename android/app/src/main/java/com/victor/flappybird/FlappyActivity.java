package com.victor.flappybird;

import org.libsdl.app.SDLActivity;

public class FlappyActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }
}
