#pragma once
#include <SDL.h>

// Utilitario para cliques de mouse e toques (touchscreen).
// Coordenadas retornadas em pixels da janela.
struct PointerPress {
    float x = 0.0f;
    float y = 0.0f;
};

// Retorna true se o evento for um clique (botao esquerdo) ou toque, preenchendo 'out'.
// Eventos de mouse sintetizados a partir de toque sao ignorados para nao contar duas vezes.
bool getPointerPress(const SDL_Event& e, int windowW, int windowH, PointerPress& out);

// Verifica se o ponto esta dentro do retangulo.
bool pointInRect(const PointerPress& p, const SDL_FRect& r);
