# MILIOGO:ERP

ERP de código aberto para computador, feito em C++17 com [wxWidgets](https://www.wxwidgets.org/). Funciona com SQLite, sem instalar nenhum servidor, ou com MySQL.

> **Em desenvolvimento.** Ainda não há versão lançada, e a estrutura do banco pode mudar sem aproveitar os dados antigos. O programa ainda não emite notas fiscais.

![Cadastro de pessoas](manual/imagens/pessoas.png)

## O que já faz

- **Pessoas:** clientes, fornecedores, transportadoras, vendedores e empresas, com endereços, telefones, e-mails e conta corrente.
- **Produtos:** categorias, marcas, famílias com variações (cor, tamanho), fotos, kits, composições e embalagens. Um gerador de grade cria todas as variações de uma vez.
- **Estoque:** entradas, saídas, transferências e ajustes, por local, lote e validade.
- **Fiscal:** famílias tributárias e alíquotas de ICMS, IBS e CBS, com as tabelas de NCM, CEST, CFOP, CNAE, IPI e PIS/Cofins já preenchidas.
- **Usuários:** permissões por grupo, com ajustes para cada usuário.
- **Exclusão reversível:** os registros excluídos dos cadastros continuam no banco e podem ser restaurados.

## Compilar

### Windows

Precisa do Visual Studio 2022 e do [vcpkg](https://vcpkg.io/), em modo clássico e integrado ao Visual Studio (`vcpkg integrate install`):

```powershell
vcpkg install wxwidgets sqlite3 libmariadb nlohmann-json --triplet x64-windows
```

Depois, abra a `ERP.sln` e compile em x64.

### Linux

Precisa do CMake 3.21, de um compilador com C++17 e do wxWidgets 3.2 ou mais novo. No Ubuntu 24.04:

```bash
sudo apt install build-essential cmake pkg-config libwxgtk3.2-dev libsqlite3-dev nlohmann-json3-dev libssl-dev libmariadb-dev
cmake --preset release
cmake --build --preset release
./build/release/ERP
```

O Ubuntu 22.04 não tem o wxWidgets 3.2 nos repositórios: compile-o a partir do [código-fonte](https://www.wxwidgets.org/downloads/).

No VSCode, com as extensões C/C++ e CMake Tools, use Ctrl+Shift+B para compilar e F5 para depurar.

A `libmariadb` é opcional nos dois sistemas. Sem ela, o programa só funciona com SQLite.

## Primeiro uso

Na primeira vez, o ERP cria um banco SQLite na pasta do executável e entra sozinho com o usuário `admin`, senha `admin`. **Troque essa senha** antes de usar o programa com dados reais.

O `config.db` (conexões e preferências) e o `erp.db` (dados) ficam ao lado do executável. Faça cópia deles, e não apague a pasta da compilação sem antes guardá-los.

Para usar o MySQL, crie um banco vazio e cadastre a conexão em **Configurações > Banco de dados**. O ERP cria as tabelas no primeiro acesso, depois de confirmar.

F1 abre a ajuda da tela. O manual completo está em [`manual/manual.html`](manual/manual.html).

## Organização do código

| Pasta | Conteúdo |
| --- | --- |
| `ERP/Class` | Classes de apoio: bancos, cadastros, estoque, usuários |
| `ERP/Ctrl` | Campos dos formulários e a tabela usada em todas as telas |
| `ERP/Dados` | Atualizações do banco e tabelas oficiais |
| `ERP/Frame` | Telas |
| `ERP/Panel` | Painéis, como o formulário montado a partir de um JSON |
| `ERP/layouts` | Campos de cada cadastro e onde são gravados no banco |
| `manual` | Manual do usuário |

As regras e convenções do projeto estão no [`CLAUDE.md`](CLAUDE.md).

## Licença

Distribuído sob a [GNU General Public License, versão 3](LICENSE). Você pode usar, estudar, modificar e redistribuir o programa. Quem distribuir uma versão modificada precisa oferecer também o código-fonte dela, sob a mesma licença. O programa é fornecido sem nenhuma garantia.

## Contato

[miliogo.com](https://miliogo.com)
