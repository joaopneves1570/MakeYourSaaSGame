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

#include "resource_dir.h"	// utility header for SearchAndSetResourceDir

using namespace std;

int main()
{
	enum class Estado
	{
		Pendente,
		Executando,
		Concluido,
	};

	atomic<Estado> estado{Estado::Pendente};
	thread tarefa;

	SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

	InitWindow(800, 600, "MakeYourSaas");
	SetTargetFPS(60);

	SearchAndSetResourceDir("resources");

	int x = 100;
	int y = 100;

	Rectangle bancada{350, 100, 80, 60};
	Rectangle alcanceBancada{338, 88, 104, 84};

	while (!WindowShouldClose())
	{
		if (IsKeyDown(KEY_D))
		{
			x += 3;
		}
		if (IsKeyDown(KEY_A))
		{
			x -= 3;
		}
		if (IsKeyDown(KEY_W))
		{
			y -= 3;
		}
		if (IsKeyDown(KEY_S))
		{
			y += 3;
		}

		Rectangle jogador{static_cast<float>(x), static_cast<float>(y), 32, 32};
		bool pertoDaBancada = CheckCollisionRecs(jogador, alcanceBancada);

		if (pertoDaBancada && IsKeyPressed(KEY_E) && estado.load() == Estado::Pendente)
		{
			estado.store(Estado::Executando);

			tarefa = thread([&estado]
			{
				this_thread::sleep_for(chrono::seconds(4));
				estado.store(Estado::Concluido);
			});
		}

		Estado atual = estado.load();

		BeginDrawing();
		ClearBackground(RAYWHITE);

		if (atual == Estado::Concluido){
			DrawText("Produzindo Código...", 700, 20, 20, BLACK);
		}
		else if (atual == Estado::Concluido)
		{
			DrawText("Código pronto!", 700, 20, 20, DARKGREEN);
		}

		DrawRectangle(x, y, 32, 32, BLUE);
		DrawRectangleRec(bancada, pertoDaBancada ? ORANGE : GREEN);

		EndDrawing();
	}

	if (tarefa.joinable())
	{
		tarefa.join();
	}

	// destroy the window and cleanup the OpenGL context
	CloseWindow();
	return 0;
}
