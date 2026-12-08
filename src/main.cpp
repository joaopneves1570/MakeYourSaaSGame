/*
Raylib example file.
This is an example main file for a simple raylib project.
Use this as a starting point or replace it with your code.

by Jeffery Myers is marked with CC0 1.0. To view a copy of this license, visit https://creativecommons.org/publicdomain/zero/1.0/

*/

#include "raylib.h"
#include <atomic>
#include <chrono>
#include <thread>
#include <semaphore>

#include "resource_dir.h" // utility header for SearchAndSetResourceDir

using namespace std;

int main()
{
	enum class Estado
	{
		Pendente,
		Executando,
		Aguardando,
		EtapaConcluida,
		Pronto,
		Entregue
	};

	enum BancadaId
	{
		Prototipo,
		Codigo,
		Visual
	};

	struct Pedido
	{
		const char *nome;
		BancadaId rota[3];
		int etapa = 0;
		atomic<Estado> estado{Estado::Pendente};
		thread tarefa{};
	};

	struct Bancada
	{
		const char *nome;
		Rectangle area;

		Pedido *emExecucao = nullptr;
		Pedido *emEspera = nullptr;

		binary_semaphore podeComecar{0};
	};

	Bancada bancadas[]{
		{"Prototipo", {550, 500, 150, 100}},
		{"Codigo", {750, 500, 150, 100}},
		{"Visual", {950, 500, 150, 100}}};

	Pedido pedidos[]{
		{"Agenda", {Codigo, Prototipo, Visual}},
		{"Catalogo", {Visual, Prototipo, Codigo}},
		{"Dashboard", {Prototipo, Visual, Codigo}},
		{"Financas", {Codigo, Visual, Prototipo}},
		{"Landing page", {Prototipo, Codigo, Visual}},
		{"Portifolio", {Visual, Codigo, Prototipo}}};

	auto colideComBancada = [&bancadas](Rectangle jogador)
	{
		for (const Bancada &bancada : bancadas)
		{
			if (CheckCollisionRecs(jogador, bancada.area))
				return true;
		}

		return false;
	};

	auto atualizarBancada = [](Bancada &bancada)
	{
		Pedido *concluido = bancada.emExecucao;

		if (concluido == nullptr ||
			concluido->estado.load() != Estado::EtapaConcluida)
			return;

		if (concluido->tarefa.joinable())
			concluido->tarefa.join();

		++concluido->etapa;
		concluido->estado.store(concluido->etapa == 3 ? Estado::Pronto
													  : Estado::Pendente);

		bancada.emExecucao = bancada.emEspera;
		bancada.emEspera = nullptr;

		if (bancada.emExecucao != nullptr)
			bancada.podeComecar.release();
	};

	int selecionado = 0;
	Rectangle entrega{700, 800, 200, 70};

	binary_semaphore vagaCodigo{1};

	SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

	InitWindow(1700, 1080, "MakeYourSaas");
	SetTargetFPS(60);

	SearchAndSetResourceDir("resources");

	int x = 800;
	int y = 200;

	const int teclas[]{KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX};
	const double limite = 45.0;
	const double inicio = GetTime();

	bool venceu = false;
	double restante = limite;
	const char *aviso = "";

	while (!WindowShouldClose())
	{
		int dx = 0;
		int dy = 0;

		if (IsKeyDown(KEY_LEFT))
			dx -= 5;
		if (IsKeyDown(KEY_DOWN))
			dy += 5;
		if (IsKeyDown(KEY_UP))
			dy -= 5;
		if (IsKeyDown(KEY_RIGHT))
			dx += 5;

		Rectangle jogador{static_cast<float>(x), static_cast<float>(y), 32, 32};

		Rectangle tentativa = jogador;
		tentativa.x += dx;

		if (!colideComBancada(tentativa))
		{
			x += dx;
			jogador = tentativa;
		}

		tentativa = jogador;
		tentativa.y += dy;

		if (!colideComBancada(tentativa))
		{
			y += dy;
			jogador = tentativa;
		}

		int bancadaPerto = -1;

		for (int i = 0; i < 3; ++i)
		{
			Rectangle area = bancadas[i].area;
			Rectangle alcance{area.x - 12, area.y - 12,
							  area.width + 24, area.height + 24};

			if (CheckCollisionRecs(jogador, alcance))
			{
				bancadaPerto = i;
				break;
			}
		}

		if (!venceu)
		{
			restante = limite - (GetTime() - inicio);
			if (restante < 0)
				restante = 0;
		}

		for (Bancada &bancada : bancadas)
		{
			atualizarBancada(bancada);
		}

		for (int i = 0; i < 6; ++i)
		{
			if (IsKeyPressed(teclas[i]))
			{
				selecionado = i;
				aviso = "";
			}
		}

		Pedido &pedido = pedidos[selecionado];

		if (!venceu && restante > 0 && IsKeyPressed(KEY_E))
		{
			aviso = "";
			Estado atual = pedido.estado.load();

			if (CheckCollisionRecs(jogador, entrega))
			{
				if (atual == Estado::Pronto)
					pedido.estado.store(Estado::Entregue);
				else if (atual != Estado::Entregue)
					aviso = "O pedido ainda tem etapas para fazer.";
			}
			else if (bancadaPerto >= 0 && atual == Estado::Pendente)
			{
				if (pedido.rota[pedido.etapa] != bancadaPerto)
				{
					aviso = "Este pedido precisa de outra bancada agora.";
				}
				else
				{
					Bancada &bancada = bancadas[bancadaPerto];

					if (bancada.emEspera != nullptr)
					{
						aviso = "Bancada cheia: um pedido produzindo e outro aguardando.";
					}
					else
					{
						bool vaiAguardar = bancada.emExecucao != nullptr;

						if (vaiAguardar)
						{
							bancada.emEspera = &pedido;
							pedido.estado.store(Estado::Aguardando);
						}
						else
						{
							bancada.emExecucao = &pedido;
							pedido.estado.store(Estado::Executando);
						}

						pedido.tarefa = thread([&pedido, &bancada, vaiAguardar]
											   {
        if (vaiAguardar)
        {
            bancada.podeComecar.acquire();
            pedido.estado.store(Estado::Executando);
        }

        this_thread::sleep_for(chrono::seconds(5));
        pedido.estado.store(Estado::EtapaConcluida); });
					}
				}
			}
		}

		venceu = true;
		for (const Pedido &item : pedidos)
		{
			if (item.estado.load() != Estado::Entregue)
				venceu = false;
		}

		BeginDrawing();
		ClearBackground(RAYWHITE);

		DrawText(TextFormat("Tempo: %.1f s", restante), 20, 15, 24, BLACK);

		for (int i = 0; i < 6; ++i)
		{
			const Pedido &item = pedidos[i];
			Estado estado = item.estado.load();

			const char *situacao = "";
			if (estado == Estado::Executando)
				situacao = " - Produzindo";
			if (estado == Estado::Pronto)
				situacao = " - Levar a entrega";
			if (estado == Estado::Entregue)
				situacao = " - Entregue";
			if (estado == Estado::Aguardando)
				situacao = " - Aguardando bancada";

			DrawText(TextFormat("%d: %s > %s > %s [%d/3]%s",
								i + 1,
								bancadas[item.rota[0]].nome,
								bancadas[item.rota[1]].nome,
								bancadas[item.rota[2]].nome,
								item.etapa, situacao),
					 200, 50 + i * 40, 30, i == selecionado ? BLUE : DARKGRAY);
		}

		for (int i = 0; i < 3; ++i)
		{
			const Bancada &bancada = bancadas[i];
			DrawRectangleRec(bancada.area, i == bancadaPerto ? ORANGE : GRAY);
			DrawText(bancada.nome, static_cast<int>(bancada.area.x),
					 static_cast<int>(bancada.area.y) - 22, 18, BLACK);
		}

		DrawRectangleRec(entrega, SKYBLUE);
		DrawText("Entrega", 700, 780, 20, BLACK);

		if (venceu)
			DrawText("Fase concluida!", 20, 560, 24, DARKGREEN);
		else if (restante <= 0)
			DrawText("Tempo esgotado!", 20, 560, 24, RED);
		else
			DrawText(aviso, 20, 560, 20, MAROON);

		DrawRectangle(x, y, 32, 32, BLUE);

		EndDrawing();
	}

	for (Bancada &bancada : bancadas)
	{
		while (bancada.emExecucao != nullptr)
		{
			bancada.emExecucao->tarefa.join();
			atualizarBancada(bancada);
		}
	}

	// destroy the window and cleanup the OpenGL context
	CloseWindow();
	return 0;
}
