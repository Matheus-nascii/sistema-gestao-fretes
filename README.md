# Biegai Osnildo — Controle de Fretes

Aplicativo desktop em C++/Qt 6 para substituir o controle manual da aba **Biegai Osnildo** da planilha fornecida.

Versão atual: **1.1.0**.

## Novidades da 1.1.0 — baixa rápida

- **Botão "✓ Dar baixa"** (atalho **Ctrl+B**): marca o frete selecionado como entregue numa janela pequena que só pede a data de entrega (já vem com a data de hoje). Não precisa mais abrir o cadastro completo.
- **Baixa em lote**: selecione vários fretes (Ctrl+clique, Shift+clique ou Ctrl+A) e dê baixa em todos de uma vez, numa única gravação.
- **Desfazer baixa**: clique direito → "Voltar para Em trânsito".
- **Atualização instantânea**: depois de salvar, só a linha alterada é redesenhada. A tabela não é mais recriada inteira, não perde a posição e não volta para o topo.
- **Ordem correta**: a lista abre com o carregamento mais recente primeiro (as cargas em trânsito ficam no topo). Antes, as datas eram ordenadas como texto ("31/08" vinha antes de "25/11"). Valores, peso e CTE também ordenam como número.
- **Busca em memória**, sem consultar o banco a cada tecla, ignorando acentos e maiúsculas ("camacari" encontra "Camaçari"), com várias palavras ("souza betim") e placa com ou sem espaço.
- **Teclado**: Ctrl+F busca, Enter na busca seleciona o primeiro resultado, Enter/duplo clique edita, Delete exclui, Ctrl+N novo frete, F5 recarrega do banco.

O banco de dados é o mesmo da 1.0.4: nenhuma tabela foi alterada, os fretes já cadastrados continuam lá.

Na primeira execução, o banco SQLite é criado e recebe automaticamente os fretes iniciais (veja **Dados de exemplo** abaixo).

## Dados de exemplo

Os fretes reais **não estão neste repositório**. No lugar deles, `data/fretes_exemplo.csv` traz **600 fretes fictícios** (motoristas, placas, CTEs e notas inventados) para testar o sistema.

Ao compilar, o CMake escolhe o arquivo de dados iniciais:

- se existir `data/biegai_osnildo.csv` (dados reais, guardado só no computador e ignorado pelo Git), usa esse;
- senão, usa `data/fretes_exemplo.csv`.

Os dados iniciais só entram quando o banco está vazio (primeira abertura). Um banco que já tem fretes nunca é alterado por eles.

## Funcionalidades

- dashboard com quantidade de fretes, cargas em trânsito, receita, custo dos motoristas e margem bruta;
- cadastro, edição e exclusão de fretes;
- pesquisa por CTE, nota fiscal, motorista, placa, origem ou destino;
- filtros por status e período de carregamento;
- status **Em trânsito** e **Entregue**;
- cobrança da Biegai por tonelada ou por valor fechado;
- pagamento do motorista por tonelada ou por valor fechado;
- cálculo automático dos totais e da margem;
- janelas redimensionáveis com rolagem automática em telas menores;
- exportação dos registros filtrados para CSV compatível com Excel;
- armazenamento local em SQLite, sem servidor e sem dependências externas além do Qt.

## Requisitos

- Qt 6.5 ou superior com os módulos **Qt Widgets** e **Qt SQL**;
- plugin SQLite do Qt, normalmente incluído na instalação Desktop;
- CMake 3.21 ou superior;
- compilador C++17 (MinGW 64-bit ou MSVC no Windows).

## Como abrir no Qt Creator

1. Extraia o arquivo ZIP do projeto.
2. Abra o Qt Creator.
3. Clique em **Open Project** e selecione `CMakeLists.txt`.
4. Escolha um kit **Desktop Qt 6.5+**.
5. Aguarde a configuração do CMake.
6. Pressione **Ctrl+R** para compilar e executar.

## Criar o ZIP que será enviado ao usuário final

1. No Qt Creator, selecione um kit **Desktop Qt 6 MinGW 64-bit** e altere o tipo de compilação de **Debug** para **Release**.
2. Compile o projeto em Release.
3. Feche o aplicativo, mas pode manter o Qt Creator aberto.
4. Dê dois cliques em `CRIAR-PACOTE-WINDOWS.bat`.
5. Quando solicitado, selecione o arquivo `CMakeCache.txt` da pasta de compilação Release.
6. O script criará `BiegaiOsnildo-Pronto-v1.1.0.zip` na Área de Trabalho.

Alternativa sem PowerShell: no Qt Creator, com a compilação em **Release**, aperte Ctrl+K, digite `cm pacote` e Enter. O zip `BiegaiOsnildo-Pronto-v1.1.0.zip` é criado ao lado da pasta do projeto.

Esse ZIP contém o executável, as DLLs do Qt, o plugin de interface do Windows, o driver SQLite e instruções para o usuário. O computador de destino não precisa ter Qt Creator ou Qt instalado.

Na primeira abertura, os dados históricos são importados automaticamente. As próximas alterações ficam salvas no banco local.

## Onde o banco fica salvo

O Qt escolhe a pasta de dados apropriada do sistema. No Windows, normalmente será uma pasta dentro de `%LOCALAPPDATA%/BiegaiOsnildo/` com o arquivo:

`biegai_osnildo.sqlite`

Para fazer backup, feche o aplicativo e copie esse arquivo. Para reiniciar a base com os dados iniciais, feche o aplicativo e remova o banco; um novo será criado na próxima execução.

## Regras de cálculo

### Por tonelada

`total = peso em kg / 1000 × tarifa por tonelada`

### Valor fechado

`total = valor informado`

### Margem bruta

`margem = receita total da Biegai − total do motorista`

A separação entre os modos é necessária porque a planilha histórica mistura tarifas por tonelada com pagamentos fechados. Na importação inicial, valores de motorista acima de R$ 1.000 foram classificados como **Valor fechado**; os demais ficaram como **Por tonelada**.

## Estrutura do projeto

- `src/`: código C++ da interface, banco e regras do negócio;
  - `freighttablemodel.*`: os fretes em memória que alimentam a tabela (atualiza linha a linha);
  - `freightfilterproxy.*`: busca, filtros e ordenação em memória;
  - `deliverydialog.*`: janela de baixa rápida;
- `data/fretes_exemplo.csv`: 600 fretes fictícios usados como dados iniciais;
- `resources/`: estilo visual e modelo do arquivo de recursos (`resources.qrc.in`);
- `tests/`: testes das regras de cálculo;
- `CMakeLists.txt`: configuração para Qt Creator/CMake.
