===============================================================================
 xtd - Guia de compilação (Windows / Visual Studio e Linux)
===============================================================================

 xtd é uma biblioteca C++23 header-only (channel, pipeline, concurrent_cache e
 logging). O sistema de build oficial é o CMake, com presets prontos em
 CMakePresets.json. O mesmo projeto é aberto diretamente pelo Visual Studio,
 VS Code, CLion ou usado pela linha de comando.

 Sumário
   1. Requisitos
   2. Estrutura do projeto
   3. Windows - Visual Studio 2022 / 2026
   4. Linux - GCC ou Clang
   5. Executando testes, samples e benchmarks
   6. Opções de build
   7. Usando a xtd em outro projeto
   8. Cobertura de código (Linux, GCC)
   9. Solução de problemas


-------------------------------------------------------------------------------
 1. REQUISITOS
-------------------------------------------------------------------------------

 Todos os sistemas
   - CMake 3.25 ou superior
   - Linux: GNU Make (pacote build-essential)
   - Windows: nada extra; o Visual Studio já traz CMake e Ninja embutidos
   - Compilador com suporte a C++23, incluindo <print>, <format> e std::jthread:
       * MSVC 19.40+          (Visual Studio 2022 17.10+ ou Visual Studio 2026)
       * GCC 14+              (GCC 15 é o usado no CI)
       * Clang 18+            (com libstdc++ 14+ ou libc++ 18+)

 Opcional
   - libcurl: transporte HTTP do xtd::otel_sink com suporte a https.
     Sem libcurl é usado o transporte nativo (sockets, só http). Com CMake a
     escolha é automática (opção XTD_OTEL_TRANSPORT); sem CMake, defina
     XTD_OTEL_TRANSPORT_CURL e linke libcurl para usá-la.


-------------------------------------------------------------------------------
 2. ESTRUTURA DO PROJETO
-------------------------------------------------------------------------------

   include/xtd/         A biblioteca: um único header por componente.
                        Adicione "include" ao include path.
     platform.h         Camada de portabilidade (POSIX / Win32): arquivos,
                        sockets, hora, processo, console, threads.
     channels.h         channel<T>, channel_reader, channel_writer
     concurrent_cache.h concurrent_cache<K, V>
     pipelines.h        pipeline, pipe_reader/writer, segmented_byte_view,
                        alocadores, pipe_utils (arquivos e qualquer fonte de
                        bytes; sockets via platform::socket_reader)
     logging.h          logger, macros LOG_*, sinks de console, arquivo e
                        OpenTelemetry (transportes curl/nativo)
   docs/                Referência das APIs (channel, pipeline, concurrent_cache)
   tests/               Testes unitários (Catch2, já incluído no repositório)
   samples/             Exemplos (channel, pipeline, stdin, chat TCP)
   benchmarks/          Benchmarks (nanobench, já incluído)
   cmake/               Módulos CMake do projeto
   CMakeLists.txt       Build principal
   CMakePresets.json    Configurações prontas para cada plataforma/compilador
   generate-vs2026.bat  Gera a solução do Visual Studio 2026 (Windows)
   run_benchmarks.sh    Executa e publica os benchmarks (Linux)
   run_benchmarks.bat   Executa e publica os benchmarks (Windows)

 Dependências entre os headers:
   channels.h, concurrent_cache.h,
   pipelines.h                    -> apenas a biblioteca padrão
   logging.h                    -> channels.h, platform.h
                                     (+ libcurl, só com XTD_OTEL_TRANSPORT_CURL)

 Uso:
   #include <xtd/channels.h>
   #include <xtd/logging.h>       // logger + todos os sinks, inclusive otel_sink

 Solução do Visual Studio:
   xtd                  projeto da biblioteca (os 5 headers + documentação;
                        header-only: nada é compilado, nenhum .lib é gerado)
   tests/               xtd_test_*  e  xtd_header_check (cada header compila
                        sozinho)                                  -> usam xtd
   samples/             xtd_sample_*                              -> usam xtd
   benchmarks/          xtd_bench_*, run_benchmarks, run_benchmark_<nome> -> usam xtd

 Todos os binários são gerados em:  build/<preset>/bin/
   xtd_test_<nome>      testes          (ex.: xtd_test_pipelines)
   xtd_sample_<nome>    exemplos        (ex.: xtd_sample_chat)
   xtd_bench_<nome>     benchmarks      (ex.: xtd_bench_channels)


-------------------------------------------------------------------------------
 3. WINDOWS - VISUAL STUDIO 2022 / 2026
-------------------------------------------------------------------------------

 3.1 Instalação
   No "Visual Studio Installer", marque a carga de trabalho:
     "Desenvolvimento para desktop com C++"
   e confirme que estes componentes estão selecionados (já vêm por padrão):
     - MSVC v143 (2022) ou v145 (2026) - ferramentas de build x64/x86
     - Ferramentas CMake do C++ para Windows
     - SDK do Windows 10/11

 Escolha UMA das três formas abaixo.

 3.2 Opção A - Abrir a pasta (recomendado)
   1. Visual Studio > Arquivo > Abrir > Pasta... > selecione a pasta "xtd".
   2. O Visual Studio lê o CMakePresets.json automaticamente.
      Na barra de ferramentas escolha o preset de configuração:
        "Windows x64 - MSVC - Debug"   ou   "Windows x64 - MSVC - Release"
   3. Compilar > Compilar Tudo  (Ctrl+Shift+B)
   4. Testes: Teste > Gerenciador de Testes > Executar Todos.
      (Os testes são registrados via CTest.)
   5. Para executar/depurar um exemplo: selecione o item de inicialização
      (ex.: "xtd_sample_chat.exe") na lista ao lado do botão verde e pressione F5.

 3.3 Opção B - Gerar uma solução (.slnx / .sln)

   Visual Studio 2026 - jeito mais fácil (não precisa instalar o CMake):
     1. Feche a solução no Visual Studio (se estiver aberta).
     2. Dê dois cliques em  generate-vs2026.bat  na raiz do projeto.
        O script localiza o Visual Studio 2026 e o CMake que vem junto com
        ele, apaga  build\windows-vs2026  e gera a solução do zero.
     3. Abra  build\windows-vs2026\xtd.slnx  no Visual Studio.

     Rode o script de novo sempre que adicionar/remover arquivos .cpp ou
     alterar os CMakeLists.txt. A solução é um arquivo gerado: não a
     versione nem edite as configurações por ela.

   Pela linha de comando ("Developer PowerShell for VS", que coloca o CMake
   do Visual Studio no PATH), na pasta do projeto:

     Visual Studio 2026:
       cmake --preset windows-vs2026
       start build\windows-vs2026\xtd.slnx

     Visual Studio 2022:
       cmake --preset windows-vs2022
       start build\windows-vs2022\xtd.sln

   Na solução, o projeto de biblioteca "xtd" fica na raiz e os demais nas
   pastas tests, samples e benchmarks (veja a seção 2). Para executar um
   exemplo, clique com o botão direito nele > "Definir como Projeto de
   Inicialização" e pressione F5. Compile normalmente (Debug/Release).
   Também é possível compilar
   e testar pela linha de comando:

       cmake --build --preset windows-vs2026-release
       ctest --preset windows-vs2026-release

   (Troque "2026" por "2022" se for o seu caso.)

 3.4 Opção C - Linha de comando (Ninja + MSVC)
   Abra o "Developer PowerShell for VS" (ou "x64 Native Tools Command Prompt")
   na pasta do projeto:

       cmake --preset windows-msvc-release
       cmake --build --preset windows-msvc-release
       ctest --preset windows-msvc-release

   Para Debug, troque "release" por "debug" nos três comandos.

   IMPORTANTE: use o Developer PowerShell / Native Tools Prompt. Em um terminal
   comum o cl.exe não está no PATH e o CMake não encontra o compilador.

 3.5 libcurl no Windows (opcional)
   Por padrão o Windows usa o transporte nativo (Winsock), sem dependências.
   Para usar libcurl (necessário apenas para endpoints https), instale via vcpkg
   e informe o toolchain:

       vcpkg install curl:x64-windows
       cmake --preset windows-msvc-release -DXTD_OTEL_TRANSPORT=CURL ^
             -DCMAKE_TOOLCHAIN_FILE=<vcpkg>\scripts\buildsystems\vcpkg.cmake


-------------------------------------------------------------------------------
 4. LINUX - GCC OU CLANG
-------------------------------------------------------------------------------

 4.1 Instalação das dependências

   Ubuntu 24.04+ / Debian 13+:
       sudo apt update
       sudo apt install -y build-essential g++-14 cmake libcurl4-openssl-dev
       # Se o g++ padrão for anterior ao 14, use g++-14 (veja 4.3).

   Fedora 40+:
       sudo dnf install -y gcc-c++ make cmake libcurl-devel

   Arch Linux:
       sudo pacman -S --needed base-devel cmake curl

   Clang (opcional):
       sudo apt install -y clang-18      # ou o pacote equivalente da distro

   Verifique as versões:
       g++ --version        (14 ou superior)
       cmake --version      (3.25 ou superior)

 4.2 Compilar e testar (GCC)
   Os presets Linux usam o gerador "Unix Makefiles" (GNU Make).
   Na pasta do projeto:

       cmake --preset linux-gcc-release
       cmake --build --preset linux-gcc-release -j "$(nproc)"
       ctest --preset linux-gcc-release

   O "-j" compila em paralelo (com Make o padrão é um arquivo por vez).
   Também é possível usar make direto na pasta gerada:

       make -C build/linux-gcc-release -j "$(nproc)"
       make -C build/linux-gcc-release xtd_sample_chat      # um projeto só

   Presets disponíveis:
       linux-gcc-debug      linux-gcc-release
       linux-clang-debug    linux-clang-release
       linux-gcc-coverage   (testes instrumentados para cobertura)

   Liste todos com:  cmake --list-presets

 4.3 Usando uma versão específica do compilador
   Os presets usam "g++" e "clang++". Para outra versão, sobrescreva:

       cmake --preset linux-gcc-release -DCMAKE_CXX_COMPILER=g++-14
       cmake --preset linux-clang-release -DCMAKE_CXX_COMPILER=clang++-18

   Obs.: ao trocar de compilador em um preset já configurado, apague antes a
   pasta build/<preset> (o CMake não permite trocar o compilador em cache).

 4.4 Sem presets
       cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
       cmake --build build -j "$(nproc)"
       ctest --test-dir build --output-on-failure

 4.5 Visual Studio no Windows compilando para Linux (opcional)
   O Visual Studio também pode compilar este projeto em uma máquina Linux remota
   ou no WSL: Abrir Pasta, escolha a conexão (Ferramentas > Opções >
   Multiplataforma) e selecione um preset "Linux - ...". Os presets Linux já
   contêm as configurações "vendor" necessárias para isso.


-------------------------------------------------------------------------------
 5. EXECUTANDO TESTES, SAMPLES E BENCHMARKS
-------------------------------------------------------------------------------

 Substitua <preset> pelo preset usado (ex.: windows-msvc-release,
 linux-gcc-release). No Windows os executáveis terminam com ".exe" e, nos
 presets de solução (windows-vs2026/2022), ficam em bin\Debug ou bin\Release.

 5.1 Testes
       ctest --preset <preset>                      # todos
       ctest --preset <preset> -R pipelines         # apenas um conjunto
       build/<preset>/bin/xtd_test_pipelines        # executando direto
       build/<preset>/bin/xtd_test_pipelines "[pipeline]" --durations yes

   Relatórios JUnit são gravados em build/<preset>/test-results/*.xml.

   Observação: o teste "otel sink test" tenta enviar logs para o host
   "otel-lgtm" (o coletor do CI). Localmente a conexão falha de forma
   controlada e o teste passa, mas leva alguns segundos.

 5.2 Samples
       build/<preset>/bin/xtd_sample_channel bounded
       build/<preset>/bin/xtd_sample_pipeline
       build/<preset>/bin/xtd_sample_stdin
       build/<preset>/bin/xtd_sample_chat [porta]       (padrão: 9090)

   Chat: conecte com um cliente TCP "cru":
       Linux:    nc localhost 9090
       Windows:  ncat localhost 9090   (Nmap)  ou  PuTTY tipo "Raw",
                 ou  telnet localhost 9090
   Pressione Enter no terminal do servidor para encerrá-lo.
   Detalhes: samples/chat.md

 5.3 Benchmarks
   Use os scripts da raiz do projeto. Eles compilam em Release, executam os
   benchmarks escolhidos e fazem commit + push dos resultados:

     Linux:
       ./run_benchmarks.sh --all                      todos
       ./run_benchmarks.sh --lib=channels             um só
       ./run_benchmarks.sh --lib=channels,pipelines   vários

     Windows (usa o CMake do Visual Studio 2026; não precisa de prompt especial):
       run_benchmarks.bat --all
       run_benchmarks.bat --lib=channels

   Benchmarks disponíveis: channels, concurrent_cache, memory_pools, pipelines.

   Opção --no-push: faz o commit, mas não envia (rode "git push" depois).

   Os resultados ficam separados por sistema:
       benchmarks/results/linux/<nome>.md
       benchmarks/results/windows/<nome>.md

   Os scripts recusam rodar se houver outras alterações não commitadas no
   repositório (assim só os resultados entram no commit). Eles usam os presets
   "linux-benchmark" e "windows-benchmark", em pastas build/ próprias, sem
   interferir nos seus outros builds.

   Sem commit (só para testar), pela linha de comando:
       cmake --preset linux-benchmark
       cmake --build --preset linux-benchmark --target run_benchmark_channels


-------------------------------------------------------------------------------
 6. OPÇÕES DE BUILD
-------------------------------------------------------------------------------

 Passe com -D<OPÇÃO>=<valor> na configuração, por exemplo:
     cmake --preset linux-gcc-release -DXTD_BUILD_BENCHMARKS=OFF

   XTD_BUILD_TESTS            ON    Compila os testes
   XTD_BUILD_SAMPLES          ON    Compila os exemplos
   XTD_BUILD_BENCHMARKS       ON    Compila os benchmarks
   XTD_WARNINGS_AS_ERRORS     ON    Avisos viram erros (/WX ou -Werror)
   XTD_ENABLE_COVERAGE        OFF   Instrumenta os testes (GCC/Clang)
   XTD_OTEL_TRANSPORT         AUTO  AUTO | CURL | NATIVE
                                    AUTO = libcurl se encontrada, senão NATIVE
   XTD_OTEL_DEBUG_TRANSPORT   OFF   Imprime requisições/respostas OTEL
   XTD_INSTALL                ON    Gera regras de instalação

 Configurações locais pessoais podem ir em CMakeUserPresets.json (ignorado
 pelo git).


-------------------------------------------------------------------------------
 7. USANDO A XTD EM OUTRO PROJETO
-------------------------------------------------------------------------------

 7.1 Como subdiretório (mais simples)
       add_subdirectory(caminho/para/xtd)
       target_link_libraries(meu_app PRIVATE xtd::xtd)

   O alvo xtd::xtd já configura: C++23, include path, threads, ws2_32 no
   Windows, libcurl (se usada) e as flags necessárias do MSVC
   (/utf-8, /Zc:preprocessor, /Zc:__cplusplus, /permissive-).
   Testes/samples/benchmarks não são compilados quando a xtd não é o projeto
   principal.

 7.2 Instalando
       cmake --preset linux-gcc-release
       cmake --install build/linux-gcc-release --prefix /opt/xtd
   No seu projeto:
       find_package(xtd CONFIG REQUIRED)        # com CMAKE_PREFIX_PATH=/opt/xtd
       target_link_libraries(meu_app PRIVATE xtd::xtd)

 7.3 Sem CMake
   Linux:
       g++ -std=c++23 -pthread -I<xtd>/include app.cpp -o app [-lcurl]
   Windows (Developer Prompt):
       cl /std:c++latest /EHsc /utf-8 /Zc:preprocessor /Zc:__cplusplus ^
          /permissive- /I<xtd>\include app.cpp ws2_32.lib

 7.4 Copiando os headers
   Por ser header-only, também basta copiar a pasta include/xtd para o seu
   projeto. channels.h, concurrent_cache.h e pipelines.h funcionam sozinhos;
   os demais precisam dos headers listados na seção 2 (Dependências).


-------------------------------------------------------------------------------
 8. COBERTURA DE CÓDIGO (LINUX, GCC)
-------------------------------------------------------------------------------

 Requer lcov (Ubuntu/Debian: sudo apt install -y lcov). Na pasta do projeto:

       cmake --preset linux-gcc-coverage
       cmake --build --preset linux-gcc-coverage -j "$(nproc)"
       cmake --build --preset linux-gcc-coverage --target coverage

 O alvo "coverage" executa todos os testes e gera o relatório HTML da
 biblioteca (include/xtd) em:

       build/linux-gcc-coverage/coverage/html/index.html

 O mesmo procedimento é usado pelo CI.


-------------------------------------------------------------------------------
 9. SOLUÇÃO DE PROBLEMAS
-------------------------------------------------------------------------------

 "'cmake' não é reconhecido como um comando..." (Windows)
   -> O CMake vem com o Visual Studio, mas não fica no PATH de um terminal
      comum. Use generate-vs2026.bat, o "Developer PowerShell for VS" ou a
      opção 3.2 (Abrir Pasta).

 generate-vs2026.bat: "... is in use"
   -> A solução está aberta no Visual Studio. Feche-a e rode de novo
      (nada é apagado enquanto a pasta estiver em uso).

 "No CMAKE_CXX_COMPILER could be found" / "cl.exe não encontrado" (Windows)
   -> Use o "Developer PowerShell for VS" ou abra pela opção 3.2/3.3.

 "Ninja not found" (Windows, presets windows-msvc-*)
   -> Use o Developer PowerShell (o Ninja do Visual Studio entra no PATH),
      generate-vs2026.bat ou o preset windows-vs2026 / vs2022.
      No Linux o Ninja não é usado.

 "fatal error: print: No such file or directory" (Linux)
   -> Seu GCC é anterior ao 14. Instale g++-14 e use
      -DCMAKE_CXX_COMPILER=g++-14 (seção 4.3).

 "CMake 3.25 or higher is required"
   -> Atualize o CMake: pacote da distro, "pip install cmake",
      "snap install cmake --classic" ou o repositório APT da Kitware.

 "XTD_OTEL_TRANSPORT=CURL but libcurl was not found"
   -> Instale libcurl (libcurl4-openssl-dev / libcurl-devel / vcpkg curl)
      ou use -DXTD_OTEL_TRANSPORT=NATIVE.

 Emojis ou cores estranhos no console do Windows
   -> O sample de chat e os benchmarks chamam
      xtd::platform::configure_console() (UTF-8 + cores ANSI); faça o mesmo
      no início do seu main().
      Prefira o Windows Terminal; o console clássico pode não ter fontes
      com emoji.

 Firewall do Windows bloqueia o chat
   -> Permita o xtd_sample_chat.exe quando o Windows perguntar, ou use apenas
      conexões locais (localhost).
