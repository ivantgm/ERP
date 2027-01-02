#pragma once

#include <wx/defs.h>
#include <wx/string.h>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

enum IdMenu
{
    ID_TerminalSQL = wxID_HIGHEST + 1,
    ID_ConfigBanco,
    ID_TrocarSessao,
    ID_AbrirJson,
    ID_AbrirCadastro,
    ID_EstruturaJson,
    ID_GruposUsuarios,
    ID_Usuarios,
    ID_UF,
    ID_Grupos,
    ID_Pessoas,
    ID_Municipios,
    ID_Transportadoras,
    ID_CFOP,
    ID_CNAE,
    ID_CEP,
    ID_Fornecedores,
    ID_Vendedores,
    ID_Empresas,
    ID_Clientes,
    ID_AliquotasICMS,
    ID_AliquotasIBSCBS,
    ID_ClassTrib,
    ID_ClassTribIS,
    ID_FamiliasTributarias,
    ID_NaturezasOperacao,
    ID_NCM,
    ID_Categorias,
    ID_FamiliasProdutos,
    ID_Unidades,
    ID_Marcas,
    ID_LocaisEstoque,
    ID_Lotes,
    ID_MovimentosEstoque,
    ID_PedidoCompra,
    ID_EntregasPendentes,
    ID_EntradaCompra,
    ID_ConferenciaCompra,
    ID_DevolucaoCompra,
    ID_ContasPagar,
    ID_ContasReceber,
    ID_PagarContas,
    ID_ReceberContas,
    ID_ExtratoContas,
    ID_LancamentosAvulsos,
    ID_TransferenciasContas,
    ID_Conciliacao,
    ID_RegrasExtrato,
    ID_FluxoCaixa,
    ID_PosicaoPessoa,
    ID_ResultadoPlano,
    ID_SaldoEstoque,
    ID_NotasFiscais,
    ID_Manifesto,
    ID_Inutilizacao,
    ID_Produtos,
    ID_CEST,
    ID_IPI,
    ID_PisCofins,
    ID_Bancos,
    ID_CarteirasCobranca,
    ID_CentrosCusto,
    ID_ContasCorrentes,
    ID_Feriados,
    ID_FormasPagamento,
    ID_CondicoesPagamento,
    ID_PlanoContas,
    ID_PovoarAleatorio,
    ID_ConversorNFe,
    ID_Ajuda
};

struct ItemMenu
{
    std::string chave;           // identifica o item nas permissoes; vazia = separador
    wxString texto;              // com o "&" e o atalho, como no wxMenu
    wxString dica;
    int id = wxID_NONE;          // comando; um item com "itens" nao tem
    std::vector<ItemMenu> itens;
    bool liberado = false;       // novo, entra habilitado nos grupos ja gravados: nao da acesso a dados
    bool so_permissao = false;   // algo que se faz dentro de uma tela: aparece nas permissoes, e nao no menu
};

// Menu do sistema. A janela principal e as permissoes usam esta mesma lista:
// item novo entra so aqui (e no Bind da FramePrincipal). As chaves sao gravadas
// no banco: nao mude nem reaproveite uma chave ja distribuida.
const std::vector<ItemMenu>& MenuDoSistema(void);

// Permissoes do menu, gravadas como JSON na coluna "menu" do grupo de usuarios:
//
// {
//     "versao": 1,
//     "itens": [
//         { "chave": "ferramentas", "texto": "Ferramentas", "habilitado": true, "modificavel": true,
//           "itens": [ { "chave": "terminal_sql", "texto": "Terminal SQL",
//                        "habilitado": false, "modificavel": false } ] }
//     ]
// }
//
// - habilitado: o usuario pode usar o item. Um menu desabilitado desabilita
//   tambem os itens dele, sem mudar o que cada um tem gravado;
// - modificavel: a permissao herdada do grupo pode ser trocada no usuario;
// - quem identifica o item e a chave; "texto" serve so para leitura.
//
// O usuario herda as do grupo. A coluna "menu" dele guarda so o que foi ajustado:
//
// { "versao": 1, "ajustes": [ { "chave": "terminal_sql", "texto": "Terminal SQL", "habilitado": true } ] }
//
// Assim, mudar o grupo muda tambem os usuarios dele: o item nao modificavel segue
// sempre o grupo, e o modificavel segue enquanto nao for ajustado no usuario.
class ClassMenu
{
public:
    using Json = nlohmann::ordered_json;

    // Tudo habilitado e modificavel, para um grupo novo.
    static Json Novo(void);

    // Le o que foi gravado e acerta com o menu atual: item que nao existe mais
    // sai, e item novo entra desabilitado e modificavel, para ninguem ganhar
    // acesso sem querer. Um submenu novo entra habilitado se reunir itens que ja
    // existiam, que seguem com a permissao de antes. Lanca ERPException se o JSON for invalido.
    static Json Ler(const Json& gravado);

    // Permissoes de um usuario, no formato acima e com mais dois campos em cada
    // item: "do_grupo", a permissao do grupo, e "ajustado". "grupo" vem de Ler(),
    // ou null para quem nao tem grupo: fica tudo desabilitado. "ajustes" e o que
    // esta gravado no usuario; vazio se nada. Lanca ERPException se for invalido.
    static Json Herdar(const Json& grupo, const Json& ajustes);
    // O que gravar no usuario, a partir das permissoes dele.
    static Json Ajustes(const Json& menu);

    // Chaves dos itens que podem ser usados, ja descontados os que ficam em um
    // menu desabilitado.
    static std::set<std::string> Habilitados(const Json& menu);
};
