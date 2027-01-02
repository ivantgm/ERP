#include "ClassMenu.h"
#include "ClassException.h"
#include <algorithm>
#include <map>

using Json = ClassMenu::Json;

namespace {
    struct Permissao
    {
        bool habilitado;
        bool modificavel;
        std::string pai_desabilitado; // menu desabilitado em que o item estava
    };
}

const std::vector<ItemMenu>& MenuDoSistema(void)
{
    static const ItemMenu SEPARADOR;
    static const std::vector<ItemMenu> menu = {
        { "arquivo", "&Arquivo", wxEmptyString, wxID_NONE, {
            { "trocar_usuario", L"&Trocar usuário ou conexão...", L"Entrar com outro usuário ou em outro banco", ID_TrocarSessao },
            SEPARADOR,
            { "sair", "&Sair\tAlt-F4", "Fechar o programa", wxID_EXIT } } },
        // Em ordem alfabetica, os submenus e os itens de cada um.
        { "cadastros", "&Cadastros", wxEmptyString, wxID_NONE, {
            { "cadastros_enderecos", L"&Endereços", wxEmptyString, wxID_NONE, {
                { "cep", "&CEP", L"Cadastrar os CEPs, que preenchem os endereços", ID_CEP },
                { "uf", "&Estados (UF)", L"Cadastrar os estados do Brasil", ID_UF },
                { "municipios", L"&Municípios", L"Cadastrar os municípios, com o código do IBGE", ID_Municipios } } },
            { "cadastros_financeiro", "Fi&nanceiro", wxEmptyString, wxID_NONE, {
                { "bancos", L"&Bancos", L"Cadastrar os bancos e as instituições de pagamento, com o número e o ISPB", ID_Bancos },
                { "carteiras_cobranca", L"Carteiras de c&obrança", L"Cadastrar as carteiras e dizer quais entram no saldo das contas", ID_CarteirasCobranca },
                { "centros_custo", L"Centros de c&usto", L"Cadastrar as partes da empresa que gastam e recebem", ID_CentrosCusto },
                { "condicoes_pagamento", L"Con&dições de pagamento", L"Cadastrar as condições, como 30/60/90 dias, que geram as parcelas", ID_CondicoesPagamento },
                { "contas_correntes", L"&Contas correntes", L"Cadastrar as contas nos bancos e os caixas", ID_ContasCorrentes },
                { "feriados", L"&Feriados", L"Cadastrar os dias em que os bancos não abrem", ID_Feriados },
                { "formas_pagamento", L"For&mas de pagamento", L"Cadastrar as formas, como PIX, dinheiro e cartão", ID_FormasPagamento },
                { "plano_contas", L"&Plano de contas", L"Cadastrar as contas que classificam as receitas e as despesas", ID_PlanoContas },
                { "regras_extrato", "&Regras do extrato", L"Cadastrar as regras que classificam as linhas do extrato do banco, como as tarifas", ID_RegrasExtrato } } },
            { "cadastros_fiscal", "&Fiscal", wxEmptyString, wxID_NONE, {
                { "aliquotas_icms", L"&Alíquotas de ICMS por estado", L"Cadastrar a alíquota interna do ICMS de cada estado, por período", ID_AliquotasICMS },
                { "aliquotas_ibs_cbs", L"Alíquotas do &IBS e da CBS", L"Cadastrar as alíquotas do IBS e da CBS, por período", ID_AliquotasIBSCBS },
                { "cest", "C&EST", L"Cadastrar os códigos da substituição tributária do ICMS", ID_CEST },
                { "cfop", "&CFOP", L"Cadastrar os códigos fiscais das operações", ID_CFOP },
                { "classificacao_ibs_cbs", L"Classificação do I&BS e da CBS", L"Cadastrar as classificações tributárias do IBS e da CBS (cClassTrib)", ID_ClassTrib },
                { "classificacao_is", L"Classificação do Imposto &Seletivo", L"Cadastrar as classificações do Imposto Seletivo (cClassTribIS)", ID_ClassTribIS },
                { "cnae", "C&NAE", L"Cadastrar as atividades econômicas", ID_CNAE },
                { "familias_tributarias", L"&Famílias tributárias", L"Cadastrar o NCM, a origem e as regras de impostos de cada tipo de produto", ID_FamiliasTributarias },
                { "ipi", "I&PI", L"Cadastrar as alíquotas do IPI de cada NCM", ID_IPI },
                { "naturezas_operacao", L"Naturezas de &operação", L"Cadastrar as naturezas de operação das notas", ID_NaturezasOperacao },
                { "ncm", "NC&M", L"Cadastrar os códigos NCM dos produtos", ID_NCM },
                { "pis_cofins", "PIS e Cofins &diferenciados", L"Cadastrar os produtos monofásicos, de alíquota zero e outros que não pagam a alíquota básica", ID_PisCofins } } },
            { "grupos", "&Grupos", L"Cadastrar os grupos de clientes, produtos e outros cadastros", ID_Grupos },
            { "cadastros_pessoas", "&Pessoas", wxEmptyString, wxID_NONE, {
                { "clientes", "&Clientes", L"Cadastrar os clientes, com os dados da pessoa, o crédito e os dependentes", ID_Clientes },
                { "empresas", "&Empresas", L"Cadastrar as suas empresas, com os dados da pessoa, o CNAE e a parte fiscal", ID_Empresas },
                { "fornecedores", "&Fornecedores", L"Cadastrar os fornecedores, com os dados da pessoa, o grupo e o site", ID_Fornecedores },
                { "pessoas", "&Pessoas", L"Cadastrar as pessoas e empresas, com endereços, telefones, e-mails e conta corrente", ID_Pessoas },
                { "transportadoras", "&Transportadoras", L"Cadastrar as transportadoras, com os dados da pessoa, o RNTRC e o site", ID_Transportadoras },
                { "vendedores", "&Vendedores", L"Cadastrar os vendedores, com os dados da pessoa, o grupo e a comissão", ID_Vendedores } } },
            { "cadastros_produtos", "P&rodutos", wxEmptyString, wxID_NONE, {
                { "categorias", "&Categorias", L"Cadastrar as categorias dos produtos, uma dentro da outra", ID_Categorias },
                { "familias_produtos", L"&Famílias", L"Cadastrar as famílias, que juntam produtos que só mudam na cor, no tamanho ou em outra opção", ID_FamiliasProdutos },
                { "locais_estoque", "&Locais de estoque", L"Cadastrar as lojas, os depósitos e os outros lugares em que o estoque fica", ID_LocaisEstoque },
                { "lotes", "L&otes", L"Cadastrar os lotes dos produtos, com a fabricação e a validade", ID_Lotes },
                { "marcas", "&Marcas", L"Cadastrar as marcas dos produtos", ID_Marcas },
                { "produtos", "&Produtos", L"Cadastrar os produtos, com o preço, as fotos, os atributos, os kits e as outras embalagens", ID_Produtos },
                { "unidades", "&Unidades", L"Cadastrar as unidades, como UN, CX e KG", ID_Unidades } } },
            { "cadastros_usuarios", L"&Usuários", wxEmptyString, wxID_NONE, {
                { "grupos_usuarios", L"&Grupos de usuários", L"Cadastrar os grupos e as permissões que os usuários herdam", ID_GruposUsuarios },
                { "usuarios", L"&Usuários", L"Cadastrar os usuários, o grupo e as permissões de cada um", ID_Usuarios } } } } },
        // O que se faz no dia a dia, e nao os cadastros.
        { "operacoes", L"O&perações", wxEmptyString, wxID_NONE, {
            { "operacoes_compras", "&Compras", wxEmptyString, wxID_NONE, {
                { "pedido_compra", "&Pedido de compra", L"Combinar com o fornecedor o que vai ser comprado, com os preços, as entregas e o pagamento", ID_PedidoCompra },
                { "entrada_compra", "&Entrada de compra", L"Lançar o que a empresa comprou, com os itens, os lotes, o custo e as parcelas", ID_EntradaCompra },
                { "conferencia_compra", L"&Conferência de compras", L"Contar a mercadoria que chegou, antes de ela entrar no estoque", ID_ConferenciaCompra },
                { "devolucao_compra", L"&Devolução de compra", L"Devolver ao fornecedor a mercadoria de uma compra, no total ou em parte", ID_DevolucaoCompra },
                { "entregas_pendentes", "E&ntregas pendentes", L"Ver o que falta chegar dos pedidos de compra, com as entregas atrasadas em destaque", ID_EntregasPendentes },
                { "aceitar_diferenca_compra", L"Aceitar diferença entre a nota e o pedido", L"Efetivar a compra diferente do pedido, quando a empresa exige permissão acima da tolerância", wxID_NONE, {}, false, true },
                { "alterar_pedido_enviado", L"Alterar pedido de compra já enviado", L"Fazer a revisão de um pedido que o fornecedor já recebeu", wxID_NONE, {}, false, true },
                { "lancar_adiantamento", L"Lançar adiantamento ao fornecedor", L"Criar a conta a pagar do sinal de um pedido de compra, e cobrar do fornecedor o que não foi usado", wxID_NONE, {}, false, true },
                { "cancelar_pedido", "Cancelar e reabrir pedido de compra", L"Cancelar o pedido, ou os itens que não vão chegar, e desfazer o cancelamento", wxID_NONE, {}, false, true },
                { "efetivar_compra", "Efetivar as compras", L"Dar entrada da compra no estoque e no contas a pagar, e atualizar o custo dos produtos", wxID_NONE, {}, false, true },
                { "estornar_compra", "Estornar as compras", L"Desfazer a compra efetivada, que volta a ficar em digitação ou conferida", wxID_NONE, {}, false, true },
                { "efetivar_devolucao_compra", L"Efetivar as devoluções de compra", L"Tirar do estoque a mercadoria devolvida, e acertar as parcelas da compra e o contas a receber", wxID_NONE, {}, false, true },
                { "desfazer_devolucao_compra", L"Desfazer as devoluções de compra", L"Desfazer a devolução efetivada, que volta a ficar em digitação", wxID_NONE, {}, false, true } } },
            { "operacoes_pagar", "Contas a &Pagar", wxEmptyString, wxID_NONE, {
                { "contas_pagar", "Contas a &pagar", L"Lançar e consultar o que a empresa tem a pagar, em uma ou mais parcelas", ID_ContasPagar },
                { "pagar_contas", "Pa&gar contas", L"Pagar uma ou várias contas, no total ou em parte", ID_PagarContas } } },
            { "operacoes_receber", "Contas a &Receber", wxEmptyString, wxID_NONE, {
                { "contas_receber", "Contas a &receber", L"Lançar e consultar o que a empresa tem a receber, em uma ou mais parcelas", ID_ContasReceber },
                { "receber_contas", "Re&ceber contas", L"Receber uma ou várias contas, no total ou em parte", ID_ReceberContas } } },
            { "operacoes_estoque", "&Estoque", wxEmptyString, wxID_NONE, {
                { "movimentos_estoque", "&Movimentos de estoque", L"Lançar as entradas, as saídas, as transferências entre locais e os ajustes do estoque", ID_MovimentosEstoque },
                { "saldo_estoque", "&Saldo do estoque", L"Ver quanto há de cada produto, por local, lote e validade", ID_SaldoEstoque } } },
            { "operacoes_financeiro", "&Financeiro", wxEmptyString, wxID_NONE, {
                { "conciliacao", L"&Conciliação bancária", L"Conferir os lançamentos com o extrato do banco, com o arquivo OFX ou à mão, e fechar o período", ID_Conciliacao },
                { "extrato_contas", "E&xtrato de contas", L"Ver o que entrou e saiu de cada conta do banco ou caixa, com o saldo", ID_ExtratoContas },
                { "fluxo_caixa", "Fluxo de caixa pre&visto", L"Ver o saldo dos próximos dias, com o que há para receber e para pagar", ID_FluxoCaixa },
                { "lancamentos_avulsos", L"&Lançamentos avulsos", L"Lançar o dinheiro que entrou ou saiu de uma conta sem ser de uma conta a pagar ou a receber", ID_LancamentosAvulsos },
                { "posicao_pessoa", L"Posiçã&o por pessoa", L"Ver o que cada pessoa deve e tem a receber, e o que já foi pago", ID_PosicaoPessoa },
                { "resultado_plano", "Re&sultado por plano de contas", L"Ver as receitas, os custos e as despesas de um período, por conta do plano", ID_ResultadoPlano },
                { "transferencias_contas", L"&Transferências entre contas", L"Passar dinheiro de uma conta do banco ou caixa para outra", ID_TransferenciasContas },
                { "estornar_baixa", "Estornar pagamentos e recebimentos", L"Desfazer o pagamento ou o recebimento de uma conta, que volta a ficar em aberto", wxID_NONE, {}, false, true },
                { "reabrir_conta", L"Reabrir período fechado", L"Permitir mudanças em um período já fechado na conciliação bancária", wxID_NONE, {}, false, true },
                { "remanejar_contas", "Remanejar contas a pagar e a receber", L"Trocar contas em aberto por outras, com novos vencimentos, e desfazer a troca", wxID_NONE, {}, false, true } } },
            { "operacoes_fiscal", "F&iscais", wxEmptyString, wxID_NONE, {
                { "inutilizacao", L"&Inutilização de números", L"Ver os números de nota que ficaram sem uso, e pedir a inutilização à Sefaz ou guardar o motivo", ID_Inutilizacao },
                { "manifesto", L"&Manifesto do destinatário", L"Buscar na Sefaz as notas que outros emitiram para a sua empresa, manifestar e baixar o XML", ID_Manifesto },
                { "notas_fiscais", "&Notas fiscais", L"Preencher as notas fiscais, NF-e e NFC-e, com os itens, o frete e o pagamento", ID_NotasFiscais },
                { "impostos_nota", L"Mudar os impostos da nota à mão", L"Trocar, nos itens da nota, o CST ou um valor de imposto que o ERP calculou", wxID_NONE, {}, false, true },
                { "emitir_nota", "Emitir as notas fiscais", L"Enviar as notas para a Sefaz autorizar", wxID_NONE, {}, false, true },
                { "cancelar_nota", L"Cancelar as notas e fazer carta de correção", L"Registrar na Sefaz o cancelamento e a carta de correção das notas autorizadas", wxID_NONE, {}, false, true },
                { "inutilizar_numeros", L"Inutilizar os números de nota sem uso", L"Pedir a inutilização à Sefaz, que não tem volta, ou só guardar o motivo, onde ela é dispensada", wxID_NONE, {}, false, true },
                { "manifestar_nota", "Manifestar as notas recebidas", L"Registrar na Sefaz a ciência, a confirmação, a operação não realizada e o desconhecimento", wxID_NONE, {}, false, true } } } } },
        { "ferramentas", "&Ferramentas", wxEmptyString, wxID_NONE, {
            { "experimentais", "&Experimentais", wxEmptyString, wxID_NONE, {
                { "abrir_arquivo_json", "Abrir Arquivo &Json", L"Montar um formulário a partir de um arquivo JSON", ID_AbrirJson },
                { "abrir_cadastro_json", "Abrir &Cadastro Json", L"Testar a tela de cadastro com um arquivo JSON", ID_AbrirCadastro },
                { "conversor_nfe", "Conversor de Schemas &NF-e", L"Gerar o catálogo de campos da nota a partir dos schemas (XSD) e comparar versões", ID_ConversorNFe },
                { "estrutura_json", "&Estrutura Json", L"Criar ou alterar a estrutura (.struct.json) de um arquivo JSON", ID_EstruturaJson },
                { "povoar_aleatorio", L"&Povoar Aleatório", L"Incluir registros inventados em todas as tabelas, para testar", ID_PovoarAleatorio } } },
            { "terminal_sql", "&Terminal SQL\tCtrl-T", "Execute comandos diretamente no banco de dados", ID_TerminalSQL } } },
        { "configuracoes", L"C&onfigurações", wxEmptyString, wxID_NONE, {
            { "banco_dados", "&Banco de dados...", L"Cadastrar conexões e escolher a padrão", ID_ConfigBanco } } },
        { "sobre", "&Sobre", wxEmptyString, wxID_NONE, {
            { "ajuda", "&Ajuda", "Abrir o manual no navegador", ID_Ajuda, {}, true },
            { "sobre_erp", "&Sobre o MILIOGO:ERP", "Nome do programa, site e e-mail", wxID_ABOUT } } },
    };
    return menu;
}

static wxString TextoSemAtalho(const ItemMenu& item)
{
    wxString texto = item.texto.BeforeFirst('\t');
    texto.Replace("&", "");
    return texto;
}

// Algum item de dentro ja estava nas permissoes gravadas.
static bool Reune(const ItemMenu& menu, const std::map<std::string, Permissao>& gravadas)
{
    return std::any_of(menu.itens.begin(), menu.itens.end(), [&](const ItemMenu& item) {
        return gravadas.count(item.chave) > 0 || Reune(item, gravadas);
    });
}

static Json MontarItens(const std::vector<ItemMenu>& itens, const std::map<std::string, Permissao>& gravadas,
    const Permissao& padrao, const std::set<std::string>& pais = {})
{
    Json lista = Json::array();
    for (const ItemMenu& item : itens) {
        if (item.chave.empty()) {
            continue;
        }
        const auto gravada = gravadas.find(item.chave);
        Permissao permissao = gravada != gravadas.end() ? gravada->second : padrao;
        if (gravada == gravadas.end()) {
            permissao.habilitado = padrao.habilitado || Reune(item, gravadas) || (item.liberado && !gravadas.empty());
        }
        else if (!permissao.pai_desabilitado.empty() && pais.count(permissao.pai_desabilitado) == 0) {
            permissao.habilitado = false; // saiu de um menu desabilitado: continua sem poder ser usado
        }
        Json no = {
            { "chave", item.chave },
            { "texto", TextoSemAtalho(item).utf8_string() },
            { "habilitado", permissao.habilitado },
            { "modificavel", permissao.modificavel }
        };
        if (!item.itens.empty()) {
            std::set<std::string> ate_aqui = pais;
            ate_aqui.insert(item.chave);
            no["itens"] = MontarItens(item.itens, gravadas, padrao, ate_aqui);
        }
        lista.push_back(std::move(no));
    }
    return lista;
}

static Json Montar(const std::map<std::string, Permissao>& gravadas, const Permissao& padrao)
{
    return { { "versao", 1 }, { "itens", MontarItens(MenuDoSistema(), gravadas, padrao) } };
}

// Pela chave, um item mantem a permissao mesmo se mudar de menu.
static void LerPermissoes(const Json& itens, std::map<std::string, Permissao>& permissoes,
    const std::string& pai_desabilitado = std::string())
{
    for (const Json& item : itens) {
        const std::string chave = item.at("chave").get<std::string>();
        const bool habilitado = item.at("habilitado").get<bool>();
        permissoes[chave] = { habilitado, item.at("modificavel").get<bool>(), pai_desabilitado };
        if (item.contains("itens")) {
            LerPermissoes(item["itens"], permissoes, habilitado ? pai_desabilitado : chave);
        }
    }
}

static void HerdarItens(Json& itens, const std::map<std::string, bool>& ajustes)
{
    for (Json& item : itens) {
        const bool do_grupo = item.at("habilitado").get<bool>();
        const auto ajuste = ajustes.find(item.at("chave").get<std::string>());
        const bool ajustado = ajuste != ajustes.end() && item.at("modificavel").get<bool>();
        item["habilitado"] = ajustado ? ajuste->second : do_grupo;
        item["do_grupo"] = do_grupo;
        item["ajustado"] = ajustado;
        if (item.contains("itens")) {
            HerdarItens(item["itens"], ajustes);
        }
    }
}

static void ListarAjustes(const Json& itens, Json& ajustes)
{
    for (const Json& item : itens) {
        if (item.at("ajustado").get<bool>()) {
            ajustes.push_back({ { "chave", item["chave"] }, { "texto", item["texto"] }, { "habilitado", item["habilitado"] } });
        }
        if (item.contains("itens")) {
            ListarAjustes(item["itens"], ajustes);
        }
    }
}

static void ListarHabilitados(const Json& itens, std::set<std::string>& chaves)
{
    for (const Json& item : itens) {
        if (item.at("habilitado").get<bool>()) {
            chaves.insert(item.at("chave").get<std::string>());
            if (item.contains("itens")) {
                ListarHabilitados(item["itens"], chaves);
            }
        }
    }
}

Json ClassMenu::Herdar(const Json& grupo, const Json& ajustes)
{
    std::map<std::string, bool> ajustados;
    try {
        if (!ajustes.empty()) {
            if (ajustes.at("versao").get<int>() != 1) {
                throw ERPException(L"As permissões do usuário foram gravadas por uma versão mais nova do ERP.");
            }
            for (const Json& ajuste : ajustes.at("ajustes")) {
                ajustados[ajuste.at("chave").get<std::string>()] = ajuste.at("habilitado").get<bool>();
            }
        }
    }
    catch (const Json::exception& e) {
        throw ERPException(wxString::Format(L"As permissões do usuário não estão no formato esperado.\n\n%s",
            wxString::FromUTF8(e.what())));
    }
    Json menu = grupo.is_null() ? Montar({}, { false, false }) : grupo;
    HerdarItens(menu["itens"], ajustados);
    return menu;
}

Json ClassMenu::Ajustes(const Json& menu)
{
    Json ajustes = Json::array();
    ListarAjustes(menu.at("itens"), ajustes);
    return { { "versao", 1 }, { "ajustes", ajustes } };
}

std::set<std::string> ClassMenu::Habilitados(const Json& menu)
{
    std::set<std::string> chaves;
    ListarHabilitados(menu.at("itens"), chaves);
    return chaves;
}

Json ClassMenu::Novo(void)
{
    return Montar({}, { true, true });
}

Json ClassMenu::Ler(const Json& gravado)
{
    std::map<std::string, Permissao> permissoes;
    try {
        if (gravado.at("versao").get<int>() != 1) {
            throw ERPException(L"As permissões do menu foram gravadas por uma versão mais nova do ERP.");
        }
        LerPermissoes(gravado.at("itens"), permissoes);
    }
    catch (const Json::exception& e) {
        throw ERPException(wxString::Format(L"As permissões do menu não estão no formato esperado.\n\n%s",
            wxString::FromUTF8(e.what())));
    }
    return Montar(permissoes, { false, true });
}
