# MILIOGO:ERP

ERP de código aberto para computador, feito em C++17 com [wxWidgets](https://www.wxwidgets.org/). Funciona com SQLite, sem instalar nenhum servidor, ou com MySQL.

> **Em desenvolvimento.** Ainda não há versão lançada, e a estrutura do banco pode mudar sem aproveitar os dados antigos. A emissão de NF-e e NFC-e ainda só funciona em homologação, o ambiente de testes da Sefaz, sem valor fiscal.

![Cadastro de pessoas](manual/imagens/pessoas.png)

## O que já faz

- **Pessoas:** clientes, fornecedores, transportadoras, vendedores e empresas, com endereços, telefones, e-mails e conta corrente.
- **Produtos:** categorias, marcas, famílias com variações (cor, tamanho), fotos, kits, composições e embalagens. Um gerador de grade cria todas as variações de uma vez. O preço de venda pode seguir o custo, pelo markup, e o ERP guarda o histórico dos preços.
- **Estoque:** entradas, saídas, transferências e ajustes, por local, lote e validade.
- **Compras:** pedido de compra, com os preços, os impostos previstos, as entregas programadas, as parcelas previstas, os anexos e o último preço pago de cada produto. As quantidades de uma família podem ser digitadas em uma tabela de cor por tamanho. Ele é impresso ou enviado por e-mail ao fornecedor, em PDF, e o ERP guarda o que foi enviado, as revisões, a confirmação do fornecedor e os cancelamentos. A entrada de compra é ligada a ele, pelo número que vem na nota ou pelo que falta chegar, e o pedido mostra o que foi recebido e o que falta. Antes de efetivar, o ERP mostra o que a nota tem de diferente do pedido, com tolerância por empresa, e uma consulta lista as entregas pendentes, com as atrasadas em destaque. O adiantamento pago ao fornecedor abate as parcelas das entradas do pedido, e o fluxo de caixa previsto mostra o que falta receber dos pedidos. Entrada de compra pelo XML da nota do fornecedor ou digitada à mão, com os itens, os lotes, o custo de cada produto e as parcelas, geradas pela condição de pagamento. A mercadoria pode ser conferida antes, com leitor de código de barras, sem ver a quantidade da nota, e o ERP mostra o que faltou, o que sobrou e o lote diferente. A nota pode vir direto do manifesto do destinatário, e o ERP avisa se o fornecedor a cancelar depois. Ao efetivar, ela alimenta o estoque, as contas a pagar e o preço dos produtos, e pode ser estornada. A mercadoria pode ser devolvida ao fornecedor, toda ou em parte: a devolução tira do estoque, abate as parcelas em aberto e deixa o resto a receber, e o ERP gera a nota fiscal dela com os impostos da nota do fornecedor.
- **Fiscal:** famílias tributárias e alíquotas de ICMS, IBS e CBS, com as tabelas de NCM, CEST, CFOP, CNAE, IPI e PIS/Cofins já preenchidas.
- **Notas fiscais:** NF-e e NFC-e, com cálculo dos impostos, inclusive IBS, CBS e Imposto Seletivo, emissão na Sefaz, cancelamento, nota complementar e inutilização de números. A NF-e tem carta de correção e contingência pela SVC, e a NFC-e, contingência offline. O DANFE sai em A4 ou em bobina de 80 ou 58 mm, na impressora ou em PDF, e pode ir por e-mail com o XML.
- **Notas recebidas:** busca na Sefaz as notas que outros emitiram para a sua empresa, registra a manifestação do destinatário e guarda o XML.
- **Contas a pagar e a receber:** parcelas, rateio por plano de contas e centro de custo, baixa de uma ou várias contas, total ou parcial, com juros, desconto e tarifa, estorno e remanejamento.
- **Caixa e bancos:** lançamentos avulsos, transferências, extrato com saldo e conciliação bancária, com a importação do arquivo OFX, regras para as tarifas e o fechamento do período.
- **Consultas financeiras:** fluxo de caixa previsto, posição por pessoa e resultado por plano de contas.
- **Usuários:** permissões por grupo, com ajustes para cada usuário.
- **Exclusão reversível:** os registros excluídos dos cadastros continuam no banco e podem ser restaurados.

Ainda faltam na emissão de notas o ambiente de produção e a nota de devolução de venda automática, que virá com o módulo de vendas. A de compra é gerada na devolução, com o XML da nota do fornecedor, e nos outros casos pode ser digitada à mão. Fora a devolução de compra, emitir uma nota não baixa o estoque nem lança no financeiro, e as notas recebidas só entram no estoque e nas contas a pagar pela entrada de compra. O PIX é só uma forma de pagamento, sem integração com o banco.

## Compilar

### Windows

Precisa do Visual Studio 2022 e do [vcpkg](https://vcpkg.io/), em modo clássico e integrado ao Visual Studio (`vcpkg integrate install`):

```powershell
vcpkg install wxwidgets sqlite3 libmariadb nlohmann-json openssl "curl[openssl]" libxml2 --triplet x64-windows
```

Depois, abra a `ERP.sln` e compile em x64.

### Linux

Precisa do CMake 3.21, de um compilador com C++17 e do wxWidgets 3.2 ou mais novo. No Ubuntu 24.04:

```bash
sudo apt install build-essential cmake pkg-config libwxgtk3.2-dev libsqlite3-dev nlohmann-json3-dev libssl-dev libcurl4-openssl-dev libxml2-dev libfontconfig-dev libmariadb-dev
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

Para emitir notas em homologação, preencha as abas Fiscal e Emissão de notas em **Cadastros > Pessoas > Empresas**, com o certificado digital A1 (arquivo PFX), e use o botão Testar Sefaz. As notas ficam em **Operações > Fiscais > Notas fiscais**.

Para usar o financeiro, cadastre a empresa e as contas em **Cadastros > Financeiro > Contas correntes**. O plano de contas, os bancos, as formas de pagamento, as condições de pagamento mais comuns e os feriados nacionais já vêm preenchidos.

Para lançar uma compra, cadastre a empresa, com a aba Compras, e um local em **Cadastros > Produtos > Locais de estoque**. Depois, use **Operações > Compras > Entrada de compra** e o botão Importar nota, com o XML do fornecedor.

F1 abre a ajuda da tela. O manual está em [`manual/manual.html`](manual/manual.html).

## Organização do código

| Pasta | Conteúdo |
| --- | --- |
| `ERP/Class` | Classes de apoio: bancos, cadastros, compras, estoque, financeiro, impostos, notas fiscais, usuários |
| `ERP/Ctrl` | Campos dos formulários e a tabela usada em todas as telas |
| `ERP/Dados` | Atualizações do banco e tabelas oficiais |
| `ERP/Frame` | Telas |
| `ERP/Panel` | Painéis, como o formulário montado a partir de um JSON |
| `ERP/esquemas` | Schemas oficiais (XSD) da NF-e e da NFC-e |
| `ERP/layouts` | Campos de cada cadastro e onde são gravados no banco |
| `manual` | Manual do usuário |
| `Terceiros/wxpdfdoc` | Biblioteca [wxPdfDocument](https://github.com/utelle/wxpdfdoc), que grava os PDFs |

As regras e convenções do projeto estão no [`CLAUDE.md`](CLAUDE.md).

## Licença

Distribuído sob a [GNU General Public License, versão 3](LICENSE). Você pode usar, estudar, modificar e redistribuir o programa. Quem distribuir uma versão modificada precisa oferecer também o código-fonte dela, sob a mesma licença. O programa é fornecido sem nenhuma garantia. A wxPdfDocument tem [licença própria](Terceiros/wxpdfdoc/LICENCE.txt).

## Contato

[miliogo.com](https://miliogo.com)
