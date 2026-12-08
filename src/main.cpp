#include "raylib.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <semaphore>
#include <span>
#include <string>
#include <system_error>
#include <thread>

namespace
{
constexpr int largura = 1000;
constexpr int altura = 640;
constexpr int maxPedidos = 6;
constexpr auto duracaoEtapa = std::chrono::seconds(5);
constexpr Rectangle entrega{400, 500, 200, 64};
constexpr std::array teclas{KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX};

enum TipoBancada { Prototipo, Codigo, Visual };
constexpr std::array nomesBancadas{"Prototipo", "Codigo", "Visual"};

struct DadosPedido
{
    const char* nome;
    std::span<const TipoBancada> rota;
};

struct ConfigFase
{
    const char* nome;
    std::span<const DadosPedido> pedidos;
    double limiteSegundos; // Zero indica uma fase sem cronometro.
};

// Configuracao: cada pedido recebe uma rota conhecida antes da partida.
constexpr std::array soCodigo{Codigo};
constexpr std::array prototipoCodigo{Prototipo, Codigo};
constexpr std::array codigoVisual{Codigo, Visual};
constexpr std::array visualPrototipo{Visual, Prototipo};
constexpr std::array codigoPrototipoVisual{Codigo, Prototipo, Visual};
constexpr std::array visualPrototipoCodigo{Visual, Prototipo, Codigo};
constexpr std::array prototipoVisualCodigo{Prototipo, Visual, Codigo};
constexpr std::array codigoVisualPrototipo{Codigo, Visual, Prototipo};
constexpr std::array prototipoCodigoVisual{Prototipo, Codigo, Visual};
constexpr std::array visualCodigoPrototipo{Visual, Codigo, Prototipo};

constexpr DadosPedido tutorial[]{
    {"Agenda", soCodigo},
    {"Landing page", soCodigo}
};

constexpr DadosPedido facil[]{
    {"Landing page", prototipoCodigo},
    {"Agenda", codigoVisual},
    {"Catalogo", visualPrototipo}
};

constexpr DadosPedido media[]{
    {"Agenda", codigoPrototipoVisual},
    {"Catalogo", visualPrototipoCodigo},
    {"Dashboard", prototipoVisualCodigo},
    {"Financas", codigoVisualPrototipo}
};

constexpr DadosPedido dificil[]{
    {"Agenda", codigoPrototipoVisual},
    {"Catalogo", visualPrototipoCodigo},
    {"Dashboard", prototipoVisualCodigo},
    {"Financas", codigoVisualPrototipo},
    {"Landing page", prototipoCodigoVisual},
    {"Portfolio", visualCodigoPrototipo}
};

constexpr ConfigFase fases[]{
    {"Fase 0 - Tutorial", tutorial, 0.0},
    {"Fase 1 - Facil", facil, 65.0},
    {"Fase 2 - Media", media, 55.0},
    {"Fase 3 - Dificil", dificil, 45.0}
};

enum class EstadoPedido { Pendente, EmEspera, Produzindo, Pronto, Entregue };

struct Pedido
{
    const DadosPedido* dados = nullptr;
    std::size_t etapa = 0;
    EstadoPedido estado = EstadoPedido::Pendente;

    // A thread de trabalho sinaliza a conclusao. A thread principal
    // le esse sinal e atualiza os demais dados do pedido.
    std::atomic<bool> terminou{false};
    std::jthread tarefa;
};

struct Bancada
{
    Rectangle area;
    Pedido* produzindo = nullptr;
    Pedido* esperando = nullptr;
    std::binary_semaphore podeComecar{0};
};

enum class Resultado { Avancar, Repetir, Sair };

void iniciarEtapa(Bancada& bancada, Pedido& pedido)
{
    const bool vaiEsperar = bancada.produzindo != nullptr;
    pedido.terminou.store(false);

    pedido.tarefa = std::jthread([&bancada, &pedido, vaiEsperar](std::stop_token parar) {
        if (vaiEsperar)
            bancada.podeComecar.acquire();

        if (parar.stop_requested())
            return;

        // A espera pode ser interrompida ao fechar, perder ou trocar de fase.
        std::mutex mutex;
        std::unique_lock trava(mutex);
        std::condition_variable_any espera;
        espera.wait_for(trava, parar, duracaoEtapa, [] { return false; });

        if (!parar.stop_requested())
            pedido.terminou.store(true);
    });

    if (vaiEsperar)
    {
        bancada.esperando = &pedido;
        pedido.estado = EstadoPedido::EmEspera;
    }
    else
    {
        bancada.produzindo = &pedido;
        pedido.estado = EstadoPedido::Produzindo;
    }
}

void atualizarBancada(Bancada& bancada)
{
    Pedido* concluido = bancada.produzindo;
    if (concluido == nullptr || !concluido->terminou.load())
        return;

    concluido->tarefa.join();
    ++concluido->etapa;
    const bool rotaCompleta = concluido->etapa == concluido->dados->rota.size();
    concluido->estado = rotaCompleta ? EstadoPedido::Pronto : EstadoPedido::Pendente;

    bancada.produzindo = bancada.esperando;
    bancada.esperando = nullptr;
    if (bancada.produzindo != nullptr)
    {
        bancada.produzindo->estado = EstadoPedido::Produzindo;
        bancada.podeComecar.release();
    }
}

void encerrarTarefas(std::span<Pedido> pedidos, std::span<Bancada> bancadas)
{
    for (Pedido& pedido : pedidos)
        pedido.tarefa.request_stop();

    // Acorda quem estiver bloqueado para que possa verificar o pedido de parada.
    for (Bancada& bancada : bancadas)
    {
        if (bancada.esperando != nullptr)
            bancada.podeComecar.release();
    }

    for (Pedido& pedido : pedidos)
    {
        if (pedido.tarefa.joinable())
            pedido.tarefa.join();
    }

    for (Bancada& bancada : bancadas)
    {
        bancada.produzindo = nullptr;
        bancada.esperando = nullptr;
    }
}

bool colideComBancada(Rectangle jogador, std::span<const Bancada> bancadas)
{
    return std::ranges::any_of(bancadas, [jogador](const Bancada& bancada) {
        return CheckCollisionRecs(jogador, bancada.area);
    });
}

void moverJogador(Rectangle& jogador, std::span<const Bancada> bancadas)
{
    int dx = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
    int dy = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP);
    float passo = 310.0f * std::min(GetFrameTime(), 0.05f);
    if (dx != 0 && dy != 0)
        passo *= 0.7071f;

    Rectangle tentativa = jogador;
    tentativa.x = std::clamp(jogador.x + dx * passo, 0.0f, largura - jogador.width);
    if (!colideComBancada(tentativa, bancadas))
        jogador.x = tentativa.x;

    tentativa = jogador;
    tentativa.y = std::clamp(jogador.y + dy * passo, 234.0f, altura - jogador.height);
    if (!colideComBancada(tentativa, bancadas))
        jogador.y = tentativa.y;
}

int encontrarBancada(Rectangle jogador, std::span<const Bancada> bancadas)
{
    for (std::size_t i = 0; i < bancadas.size(); ++i)
    {
        Rectangle area = bancadas[i].area;
        Rectangle alcance{area.x - 16, area.y - 16, area.width + 32, area.height + 32};
        if (CheckCollisionRecs(jogador, alcance))
            return static_cast<int>(i);
    }
    return -1;
}

const char* interagir(Rectangle jogador, int bancadaPerto, Pedido& pedido,
                     std::span<Bancada> bancadas)
{
    if (CheckCollisionRecs(jogador, entrega))
    {
        if (pedido.estado == EstadoPedido::Pronto)
        {
            pedido.estado = EstadoPedido::Entregue;
            return "Pedido entregue!";
        }
        return "Selecione um pedido pronto para entregar.";
    }

    if (bancadaPerto < 0)
        return "Aproxime-se de uma bancada ou da entrega.";

    if (pedido.estado != EstadoPedido::Pendente)
        return "Escolha um pedido que ainda precisa de uma bancada.";

    const TipoBancada proxima = pedido.dados->rota[pedido.etapa];
    if (proxima != bancadaPerto)
        return TextFormat("Proxima bancada deste pedido: %s.", nomesBancadas[proxima]);

    Bancada& bancada = bancadas[bancadaPerto];
    if (bancada.esperando != nullptr)
        return "Bancada cheia: um pedido produzindo e outro em espera.";

    try
    {
        iniciarEtapa(bancada, pedido);
    }
    catch (const std::system_error&)
    {
        return "Nao foi possivel iniciar a thread. Tente novamente.";
    }
    return "";
}

const char* textoEstado(EstadoPedido estado)
{
    switch (estado)
    {
        case EstadoPedido::Pendente:   return "Pendente";
        case EstadoPedido::EmEspera:   return "Aguardando";
        case EstadoPedido::Produzindo: return "Produzindo";
        case EstadoPedido::Pronto:     return "Pronto para entrega";
        case EstadoPedido::Entregue:  return "Entregue";
    }
    return "";
}

void desenharPartida(const ConfigFase& fase, std::span<const Pedido> pedidos,
                     std::span<const Bancada> bancadas, Rectangle jogador,
                     int selecionado, int bancadaPerto, double restante,
                     const std::string& aviso)
{
    BeginDrawing();
    ClearBackground(RAYWHITE);

    DrawText(fase.nome, 24, 18, 28, BLACK);
    if (fase.limiteSegundos > 0)
        DrawText(TextFormat("Tempo: %.1f s", restante), 790, 20, 24,
                 restante <= 10 ? MAROON : DARKGRAY);

    DrawText(TextFormat("Setas direcionais: mover    1 a %d: selecionar pedido    E: interagir",
                        static_cast<int>(pedidos.size())), 24, 56, 18, DARKGRAY);

    for (std::size_t i = 0; i < pedidos.size(); ++i)
    {
        const Pedido& pedido = pedidos[i];
        std::string linha = std::to_string(i + 1) + ". " + pedido.dados->nome + "   ";
        for (std::size_t etapa = 0; etapa < pedido.dados->rota.size(); ++etapa)
        {
            if (etapa > 0)
                linha += " > ";
            linha += nomesBancadas[pedido.dados->rota[etapa]];
        }
        linha += "   ";
        linha += std::to_string(pedido.etapa) + "/" + std::to_string(pedido.dados->rota.size());
        linha += "   ";
        linha += textoEstado(pedido.estado);

        const int y = 83 + static_cast<int>(i) * 24;
        if (static_cast<int>(i) == selecionado)
            DrawRectangle(16, y - 3, largura - 32, 24, Color{224, 236, 251, 255});
        DrawText(linha.c_str(), 24, y, 17, BLACK);
    }

    DrawLine(24, 232, largura - 24, 232, LIGHTGRAY);
    for (std::size_t i = 0; i < bancadas.size(); ++i)
    {
        const Bancada& bancada = bancadas[i];
        const int x = static_cast<int>(bancada.area.x);
        const int y = static_cast<int>(bancada.area.y);
        DrawRectangleRec(bancada.area, static_cast<int>(i) == bancadaPerto ? ORANGE : LIGHTGRAY);
        DrawText(nomesBancadas[i], x + 8, y + 8, 20, BLACK);
        DrawText(TextFormat("Fazendo: %s", bancada.produzindo ? bancada.produzindo->dados->nome : "-"),
                 x + 8, y + 38, 15, BLACK);
        DrawText(TextFormat("Espera: %s", bancada.esperando ? bancada.esperando->dados->nome : "-"),
                 x + 8, y + 59, 15, BLACK);
    }

    DrawRectangleRec(entrega, SKYBLUE);
    DrawText("Entrega", static_cast<int>(entrega.x) + 12,
             static_cast<int>(entrega.y) + 12, 22, BLACK);
    DrawRectangleRec(jogador, BLUE);

    DrawText(aviso.c_str(), 24, 604, 18, MAROON);
    EndDrawing();
}

void desenharResultado(const char* titulo, const char* instrucao)
{
    BeginDrawing();
    ClearBackground(RAYWHITE);
    DrawText(titulo, (largura - MeasureText(titulo, 36)) / 2, 265, 36, BLACK);
    DrawText(instrucao, (largura - MeasureText(instrucao, 22)) / 2, 320, 22, DARKGRAY);
    EndDrawing();
}

Resultado jogarFase(const ConfigFase& fase, bool ultima)
{
    // Cada chamada cria uma partida nova na mesma janela.
    std::array<Pedido, maxPedidos> pedidos;
    std::span ativos = std::span(pedidos).first(fase.pedidos.size());
    for (std::size_t i = 0; i < ativos.size(); ++i)
        ativos[i].dados = &fase.pedidos[i];

    Bancada bancadas[]{
        {{150, 325, 200, 84}},
        {{400, 325, 200, 84}},
        {{650, 325, 200, 84}}
    };

    Rectangle jogador{482, 260, 34, 34};
    const double inicio = GetTime();
    int selecionado = 0;
    std::string aviso = fase.limiteSegundos == 0
        ? "Tutorial: envie os dois pedidos para Codigo, depois leve-os a Entrega."
        : "";
    constexpr auto venceu = [](const Pedido& pedido) {
        return pedido.estado == EstadoPedido::Entregue;
    };

    // Primeiro, roda a partida. Depois, mostra apenas o resultado.
    bool vitoria = false;
    bool derrota = false;
    while (!WindowShouldClose())
    {
        const double restante = std::max(0.0, fase.limiteSegundos - (GetTime() - inicio));
        if (fase.limiteSegundos > 0 && restante <= 0)
        {
            derrota = true;
            break;
        }

        for (Bancada& bancada : bancadas)
            atualizarBancada(bancada);

        for (std::size_t i = 0; i < ativos.size(); ++i)
        {
            if (IsKeyPressed(teclas[i]))
            {
                selecionado = static_cast<int>(i);
                aviso.clear();
            }
        }

        moverJogador(jogador, bancadas);
        const int bancadaPerto = encontrarBancada(jogador, bancadas);
        if (IsKeyPressed(KEY_E))
            aviso = interagir(jogador, bancadaPerto, ativos[selecionado], bancadas);

        if (std::ranges::all_of(ativos, venceu))
        {
            vitoria = true;
            break;
        }

        desenharPartida(fase, ativos, bancadas, jogador, selecionado, bancadaPerto, restante, aviso);
    }

    encerrarTarefas(ativos, bancadas);
    if (!vitoria && !derrota)
        return Resultado::Sair;

    const char* titulo = "Tempo esgotado!";
    const char* instrucao = "Pressione Enter para tentar novamente.";
    if (vitoria)
    {
        titulo = "Fase concluida!";
        if (fase.limiteSegundos == 0)
            titulo = "Tutorial concluido!";
        if (ultima)
            titulo = "Jogo concluido!";
        instrucao = ultima ? "Pressione Enter para sair." : "Pressione Enter para continuar.";
    }

    while (!WindowShouldClose())
    {
        if (IsKeyPressed(KEY_ENTER))
            return vitoria ? Resultado::Avancar : Resultado::Repetir;

        desenharResultado(titulo, instrucao);
    }

    return Resultado::Sair;
}
} // namespace

int main()
{
    InitWindow(largura, altura, "Make Your SaaS");
    SetTargetFPS(60);

    for (std::size_t atual = 0; atual < std::size(fases);)
    {
        const Resultado resultado = jogarFase(fases[atual], atual + 1 == std::size(fases));
        if (resultado == Resultado::Sair)
            break;
        if (resultado == Resultado::Avancar)
            ++atual;
    }

    CloseWindow();
    return 0;
}
