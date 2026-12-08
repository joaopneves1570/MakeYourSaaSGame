# MakeYourSaaSGame

Minigame de Sistemas Operacionais I (SSC0140), desenvolvido em C++20 com raylib. Você gerencia uma micro-SaaS e precisa preparar e entregar seis pedidos antes que o tempo acabe. O desafio é escolher quais pedidos iniciar primeiro para manter as três bancadas produzindo.

## Baixar o projeto

Com o Git instalado, abra um terminal e execute:

```sh
git clone https://github.com/joaopneves1570/MakeYourSaaSGame.git
cd MakeYourSaaSGame
```

Os comandos abaixo partem da raiz do projeto, onde ficam as pastas `src/` e `build/`. Na primeira configuração, o Premake baixa o código-fonte da raylib automaticamente. Essa etapa precisa de internet.

## Compilar e rodar no Windows

Você precisa de um compilador **MinGW-w64 de 64 bits** com suporte a C++20 e ao cabeçalho `<semaphore>`, além do GNU Make. Uma opção é o [w64devkit](https://github.com/skeeto/w64devkit/releases).

### Pelo terminal

Abra o terminal do seu compilador na pasta do projeto. Se estiver usando o w64devkit, use o terminal aberto por `w64devkit.exe`. Gere o Makefile para Windows:

```sh
cd build
./premake5.exe gmake
cd ..
```

Com o w64devkit, compile com `make`. Se a sua instalação do MinGW-w64 fornece o comando `mingw32-make`, use esse comando para compilar. Quando a compilação terminar, inicie o jogo na raiz do projeto:

```sh
./bin/Debug/MakeYourSaaSGame.exe
```

### Pelo VS Code

Se o seu MinGW-w64 disponibiliza `mingw32-make.exe` e `gdb.exe` no `PATH`, abra **a pasta inteira do projeto** no VS Code com a extensão C/C++ instalada. Pressione **F5** para compilar e rodar. Se o VS Code pedir uma configuração, escolha **Debug**.

## Compilar e rodar no Ubuntu

Em uma sessão com ambiente gráfico, instale o compilador e as dependências da raylib:

```bash
sudo apt update
sudo apt install build-essential git libasound2-dev libx11-dev \
  libxrandr-dev libxi-dev libgl1-mesa-dev libglu1-mesa-dev \
  libxcursor-dev libxinerama-dev libwayland-dev libxkbcommon-dev
```

Na raiz do projeto, gere o Makefile para Linux, compile e rode:

```bash
cd build
chmod +x premake5
./premake5 gmake
cd ..
make
./bin/Debug/MakeYourSaaSGame
```

Depois de editar `src/main.cpp`, rode `make` novamente antes de abrir o jogo. Se você criou ou renomeou um arquivo-fonte, gere o Makefile outra vez para atualizar a lista de arquivos do projeto.

## Como jogar

Os controles e as regras abaixo se referem à versão com seis pedidos. Se o seu clone abrir a versão com uma bancada, atualize o código para a revisão da fase completa antes de testar esses controles.

| Tecla | Ação |
|---|---|
| `←`, `↑`, `→`, `↓` | Mover o jogador |
| `1` a `6` | Selecionar um pedido |
| `E` | Enviar o pedido à bancada próxima ou entregá-lo na área de entrega |
| `Esc` | Sair |

Na fase de seis pedidos, a lista na tela mostra a rota de cada pedido pelas bancadas de **Protótipo**, **Código** e **Visual**. A bancada só aceita o pedido se for a próxima da rota. Cada etapa leva cinco segundos.

Em cada bancada cabe **um pedido produzindo e um aguardando**. Quando o primeiro termina, o segundo começa automaticamente. Com as duas posições ocupadas, o jogador precisa voltar mais tarde. Depois das três etapas, leve o pedido à área de entrega e pressione **E**. A fase termina em vitória quando os seis pedidos são entregues dentro do tempo.

## Threads e semáforos

A thread principal lê o teclado, desenha a tela e atualiza o cronômetro. Cada etapa aceita por uma bancada usa uma `std::thread` para simular o tempo de produção, de modo que o jogador possa continuar se movimentando.

Cada bancada tem um `std::binary_semaphore`, inicializado com zero. A thread do pedido em espera bloqueia em `acquire()`. Quando a etapa anterior termina, a thread principal promove o próximo pedido e chama `release()` para permitir que ele comece. O estado dos pedidos usa `std::atomic` para que a thread de trabalho possa sinalizar a conclusão enquanto a thread principal consulta esse estado.

## Problemas comuns

- **O build ainda procura `src/main.c`.** Gere o Makefile de novo para atualizar a referência para `src/main.cpp`. No Windows, o script `build-MinGW-W64.bat` também regenera o Makefile.
- **O compilador não encontra `<semaphore>` ou `std::binary_semaphore`.** Confira qual compilador está sendo usado com `g++ --version` e confirme que ele oferece suporte a C++20. A configuração do projeto fica em `build/premake5.lua`.
- **O F5 abriu uma versão anterior.** Rode a tarefa de build com `Ctrl+Shift+B` e veja se surgiu um erro no terminal antes de tentar executar novamente.

Para detalhes do ambiente de compilação, consulte o [raylib Quickstart](https://github.com/raylib-extras/raylib-quickstart) e a [documentação da raylib para Linux](https://github.com/raysan5/raylib/wiki/Working-on-GNU-Linux).
