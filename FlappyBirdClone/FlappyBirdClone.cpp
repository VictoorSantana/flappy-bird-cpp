#include <SDL.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
#include "PointerInput.h"
#include <atomic>
#include <cmath>
#include <random>
#include <string>
#include <vector>

static bool rectsOverlap(const SDL_FRect& a, const SDL_FRect& b)
{
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

// No Android os assets ficam dentro do APK e sao lidos via SDL_RWops, relativos a pasta assets/.
static std::string assetPath(const char* file)
{
#ifdef __ANDROID__
    return file;
#else
    static const std::string dir = [] {
        char* base = SDL_GetBasePath();
        std::string s = std::string(base ? base : "") + "assets/";
        SDL_free(base);
        return s;
    }();
    return dir + file;
#endif
}

static std::vector<unsigned char> readAsset(const char* file)
{
    std::vector<unsigned char> data;
    SDL_RWops* rw = SDL_RWFromFile(assetPath(file).c_str(), "rb");
    if (!rw) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao abrir %s: %s", file, SDL_GetError());
        return data;
    }
    const Sint64 size = SDL_RWsize(rw);
    if (size > 0) {
        data.resize((size_t)size);
        if (SDL_RWread(rw, data.data(), 1, data.size()) != data.size()) data.clear();
    }
    SDL_RWclose(rw);
    return data;
}

static SDL_Texture* createTexture(SDL_Renderer* renderer, const std::vector<unsigned char>& png)
{
    int w, h, n;
    unsigned char* pixels = stbi_load_from_memory(png.data(), (int)png.size(), &w, &h, &n, 4);
    if (!pixels) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao decodificar imagem: %s", stbi_failure_reason());
        return nullptr;
    }
    SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    SDL_UpdateTexture(tex, nullptr, pixels, w * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    stbi_image_free(pixels);
    return tex;
}

struct Sfx {
    void* pcm = nullptr;
    ma_audio_buffer buffer;
    ma_sound sound;
    bool ok = false;

    bool load(ma_engine& engine, const char* file)
    {
        const std::vector<unsigned char> data = readAsset(file);
        if (data.empty()) return false;
        ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, ma_engine_get_channels(&engine), ma_engine_get_sample_rate(&engine));
        ma_uint64 frames = 0;
        if (ma_decode_memory(data.data(), data.size(), &cfg, &frames, &pcm) != MA_SUCCESS) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao decodificar som %s", file);
            return false;
        }
        const ma_audio_buffer_config bc = ma_audio_buffer_config_init(ma_format_f32, cfg.channels, frames, pcm, nullptr);
        if (ma_audio_buffer_init(&bc, &buffer) != MA_SUCCESS) {
            ma_free(pcm, nullptr);
            pcm = nullptr;
            return false;
        }
        if (ma_sound_init_from_data_source(&engine, &buffer, 0, nullptr, &sound) != MA_SUCCESS) {
            ma_audio_buffer_uninit(&buffer);
            ma_free(pcm, nullptr);
            pcm = nullptr;
            return false;
        }
        return ok = true;
    }

    void play()
    {
        if (!ok) return;
        ma_sound_seek_to_pcm_frame(&sound, 0);
        ma_sound_start(&sound);
    }

    void unload()
    {
        if (!ok) return;
        ma_sound_uninit(&sound);
        ma_audio_buffer_uninit(&buffer);
        ma_free(pcm, nullptr);
        pcm = nullptr;
        ok = false;
    }
};

static std::atomic<bool> g_autoPause{ false };
static ma_engine* g_audio = nullptr;

// Chamado assim que o app vai para segundo plano / volta (Android), antes da fila de eventos.
static int SDLCALL onAppEvent(void*, SDL_Event* e)
{
    if (e->type == SDL_APP_WILLENTERBACKGROUND) {
        g_autoPause = true;
        if (g_audio) ma_engine_stop(g_audio);
    } else if (e->type == SDL_APP_DIDENTERFOREGROUND) {
        if (g_audio) ma_engine_start(g_audio);
    }
    return 0;
}

int main(int argc, char* argv[])
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init falhou: %s", SDL_GetError());
        return 1;
    }

    const int W = 400, H = 800;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait");
    SDL_AddEventWatch(onAppEvent, nullptr);
    SDL_Window* window = SDL_CreateWindow("Flappy Bird Clone", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!window || !renderer) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Erro: %s", SDL_GetError());
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, W, H);

    const std::vector<unsigned char> atlasData = readAsset("miscellaneous.png");
    SDL_Texture* atlas = createTexture(renderer, atlasData);
    if (!atlas) return 1;

    const SDL_Rect bgSrc{ 0, 0, 144, 256 };
    const float scale = (float)H / bgSrc.h;
    const float tileW = bgSrc.w * scale;
    const SDL_Rect groundSrc{ 292, 0, 168, 56 };
    const float groundW = groundSrc.w * scale, groundH = groundSrc.h * scale;
    const float speed = 100.0f;
    float scroll = 0.0f;
    const SDL_Rect birdFrames[3] = { { 3, 491, 17, 12 }, { 31, 491, 17, 12 }, { 59, 491, 17, 12 } };
    const int birdSeq[4] = { 0, 1, 2, 1 };
    const float birdFps = 10.0f;
    float birdTime = 0.0f;
    const float birdX = 40.0f;
    const float birdW = birdFrames[0].w * scale;
    const float birdH = birdFrames[0].h * scale;
    const float birdMaxY = H - groundH - birdH;
    const float gravity = 2200.0f;
    const float jumpVelocity = -650.0f;
    float birdY = (H - birdH) / 2;
    float birdVy = 0.0f;
    const SDL_Rect pauseSrc{ 121, 306, 13, 14 };
    const SDL_Rect playSrc{ 354, 118, 52, 29 };
    const SDL_Rect logoSrc{ 351, 91, 89, 24 };
    const float margin = 25.0f;
    const SDL_FRect pauseBtn{ margin, margin, pauseSrc.w * scale, pauseSrc.h * scale };
    const float playW = playSrc.w * scale, playH = playSrc.h * scale;
    const float logoW = logoSrc.w * scale, logoH = logoSrc.h * scale;
    const SDL_FRect playBtn{ (W - playW) / 2, (H - playH) / 2, playW, playH };
    const SDL_FRect logo{ (W - logoW) / 2, playBtn.y - logoH - 30.0f, logoW, logoH };
    const SDL_Rect digitSrc[10] = {
        { 496, 60, 12, 18 }, { 136, 455, 12, 18 }, { 292, 160, 12, 18 }, { 306, 160, 12, 18 }, { 320, 160, 12, 18 },
        { 334, 160, 12, 18 }, { 292, 184, 12, 18 }, { 306, 184, 12, 18 }, { 320, 184, 12, 18 }, { 334, 184, 12, 18 }
    };
    bool paused = true;

    ma_engine audio;
    Sfx sfxWing, sfxDie, sfxPoint;
    const bool audioOk = ma_engine_init(nullptr, &audio) == MA_SUCCESS;
    if (audioOk) {
        g_audio = &audio;
        sfxWing.load(audio, "sfx_wing.mp3");
        sfxDie.load(audio, "sfx_die.mp3");
        sfxPoint.load(audio, "sfx_point.mp3");
    } else SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Falha ao iniciar audio");

    struct PipePair {
        float x;
        float gapY;
        bool scored;
    };
    const SDL_Rect pipeTopSrc{ 56, 323, 26, 160 };
    const SDL_Rect pipeBottomSrc{ 84, 323, 26, 160 };
    const float pipeL = pipeTopSrc.w * scale;
    const float pipeFullH = pipeTopSrc.h * scale;
    const float gapH = 250.0f;
    const float pipeSpacing = 240.0f;
    const float pipeMargin = 100.0f;
    const float playH_ = H - groundH;
    const int pipeCount = (int)std::ceil((W + pipeL) / pipeSpacing) + 1;
    std::mt19937 rng{ std::random_device{}() };
    auto randomGapY = [&]() {
        return std::uniform_real_distribution<float>(pipeMargin, playH_ - pipeMargin - gapH)(rng);
    };
    std::vector<PipePair> pipes;
    int score = 0;
    bool dead = false;

    auto resetGame = [&]() {
        pipes.clear();
        for (int i = 0; i < pipeCount; i++) pipes.push_back({ W + i * pipeSpacing, randomGapY(), false });
        birdY = (H - birdH) / 2;
        birdVy = 0.0f;
        scroll = 0.0f;
        score = 0;
        dead = false;
    };
    resetGame();
    Uint64 last = SDL_GetPerformanceCounter();

    bool running = true;
    while (running) {
        SDL_Event e;
        PointerPress press;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            else if (e.type == SDL_RENDER_DEVICE_RESET) {
                SDL_DestroyTexture(atlas);
                atlas = createTexture(renderer, atlasData);
            } else if (getPointerPress(e, W, H, press)) {
                if (!paused && pointInRect(press, pauseBtn)) paused = true;
                else if (paused && pointInRect(press, playBtn)) paused = false;
                else if (!paused && dead) {
                    if (birdY >= birdMaxY) resetGame();
                } else if (!paused && press.y > 50.0f) {
                    birdVy = jumpVelocity;
                    sfxWing.play();
                }
            }
        }
        if (g_autoPause.exchange(false)) paused = true;

        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        if (!paused) {
            if (!dead) {
                scroll = std::fmod(scroll + speed * dt, groundW);
                birdTime += dt;
                for (auto& p : pipes) p.x -= speed * dt;
                for (auto& p : pipes) {
                    if (p.x + pipeL < 0.0f) {
                        float maxX = pipes[0].x;
                        for (auto& q : pipes) maxX = std::fmax(maxX, q.x);
                        p.x = maxX + pipeSpacing;
                        p.gapY = randomGapY();
                        p.scored = false;
                    }
                    if (!p.scored && p.x + pipeL < birdX) {
                        p.scored = true;
                        score++;
                        sfxPoint.play();
                    }
                }
            }
            birdVy += gravity * dt;
            birdY += birdVy * dt;
            if (birdY > birdMaxY) {
                birdY = birdMaxY;
                birdVy = 0.0f;
                if (!dead) sfxDie.play();
                dead = true;
            }
            if (!dead) {
                const float hit = 4.0f;
                const SDL_FRect b{ birdX + hit, birdY + hit, birdW - 2 * hit, birdH - 2 * hit };
                for (const auto& p : pipes) {
                    const SDL_FRect top{ p.x, 0.0f, pipeL, p.gapY };
                    const SDL_FRect bottom{ p.x, p.gapY + gapH, pipeL, H - (p.gapY + gapH) };
                    if (rectsOverlap(b, top) || rectsOverlap(b, bottom)) {
                        dead = true;
                        sfxDie.play();
                        break;
                    }
                }
            }
            if (birdY < 0.0f) {
                birdY = 0.0f;
                birdVy = 0.0f;
            }
        }

        SDL_RenderClear(renderer);
        for (float x = 0.0f; x < W; x += tileW) {
            SDL_FRect dst{ x, 0.0f, tileW, (float)H };
            SDL_RenderCopyF(renderer, atlas, &bgSrc, &dst);
        }
        for (const auto& p : pipes) {
            SDL_FRect top{ p.x, p.gapY - pipeFullH, pipeL, pipeFullH };
            SDL_FRect bottom{ p.x, p.gapY + gapH, pipeL, pipeFullH };
            SDL_RenderCopyF(renderer, atlas, &pipeTopSrc, &top);
            SDL_RenderCopyF(renderer, atlas, &pipeBottomSrc, &bottom);
        }
        for (float x = -scroll; x < W; x += groundW) {
            SDL_FRect dst{ std::floor(x), (float)H - groundH, std::ceil(groundW) + 1.0f, groundH };
            SDL_RenderCopyF(renderer, atlas, &groundSrc, &dst);
        }

        const SDL_Rect& bs = birdFrames[birdSeq[(int)(birdTime * birdFps) % 4]];
        SDL_FRect bird{ birdX, birdY, bs.w * scale, bs.h * scale };
        double angle = std::fmax(-25.0, std::fmin(90.0, birdVy * 0.12));
        SDL_RenderCopyExF(renderer, atlas, &bs, &bird, angle, nullptr, SDL_FLIP_NONE);

        {
            const std::string digits = std::to_string(score);
            const float dw = digitSrc[0].w * scale, dh = digitSrc[0].h * scale, gap = scale;
            float x = (W - (digits.size() * (dw + gap) - gap)) / 2;
            for (char c : digits) {
                SDL_FRect dst{ x, margin, dw, dh };
                SDL_RenderCopyF(renderer, atlas, &digitSrc[c - '0'], &dst);
                x += dw + gap;
            }
        }

        if (paused) {
            SDL_RenderCopyF(renderer, atlas, &logoSrc, &logo);
            SDL_RenderCopyF(renderer, atlas, &playSrc, &playBtn);
        } else {
            SDL_RenderCopyF(renderer, atlas, &pauseSrc, &pauseBtn);
        }

        SDL_RenderPresent(renderer);
    }

    sfxWing.unload();
    sfxDie.unload();
    sfxPoint.unload();
    if (audioOk) {
        g_audio = nullptr;
        ma_engine_uninit(&audio);
    }
    SDL_DelEventWatch(onAppEvent, nullptr);
    SDL_DestroyTexture(atlas);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
