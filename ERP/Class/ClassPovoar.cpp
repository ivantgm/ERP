#include "ClassPovoar.h"
#include "ClassAdiantamento.h"
#include "ClassCompra.h"
#include "ClassConferenciaCompra.h"
#include "ClassDevolucaoCompra.h"
#include "ClassEfetivacaoCompra.h"
#include "ClassPreco.h"
#include "ClassEstoque.h"
#include "ClassConciliacao.h"
#include "ClassImagem.h"
#include "ClassRemanejamento.h"
#include "ClassMenu.h"
#include "ClassNotaFiscal.h"
#include "ClassControlePedido.h"
#include "ClassDocumentoPedido.h"
#include "ClassPedidoCompra.h"
#include "Util.h"
#include <wx/datetime.h>
#include <wx/dcmemory.h>
#include <algorithm>
#include <set>

using Json = ClassCadastro::Json;

static const size_t QUANTIDADE = 5; // em cada tabela

// Bits de grupo.cadastro, na ordem das flags de layouts/grupo.struct.json.
static const int GRUPO_CLIENTE = 1, GRUPO_FORNECEDOR = 2, GRUPO_PRODUTO = 4, GRUPO_TRANSPORTADORA = 8, GRUPO_VENDEDOR = 16;

static const std::vector<wxString> NOMES = { "Astolfo", L"Bráulio", "Clotilde", "Creusa", "Ermengarda", "Filomena", "Genoveva",
    "Gertrudes", "Hermenegildo", "Juvenal", L"Petronília", "Romualdo", "Serafina", "Ubirajara", "Waldisney", "Zenaide" };
static const std::vector<wxString> SOBRENOMES = { "Bem-te-vi", "Cafezinho", "da Goiabada", L"da Paçoca", "da Rapadura", "das Couves",
    "do Cuscuz", "dos Boletos", "Jabuticaba", L"Pão de Queijo", "Quaresmeira", "Sossegado", L"Tamanduá", L"Trovão", L"Vatapá" };

ClassPovoar::ClassPovoar(ClassDatabase& database)
    : database(database), sorteio(std::random_device()())
{
}

// ---- Sorteios

int ClassPovoar::Entre(int minimo, int maximo)
{
    return std::uniform_int_distribution<int>(minimo, maximo)(sorteio);
}

double ClassPovoar::Valor(int minimo, int maximo)
{
    return Entre(minimo * 100, maximo * 100) / 100.0;
}

std::string ClassPovoar::Data(int ano_minimo, int ano_maximo)
{
    return wxString::Format("%d-%02d-%02d", Entre(ano_minimo, ano_maximo), Entre(1, 12), Entre(1, 28)).utf8_string();
}

std::string ClassPovoar::DiasAtras(int minimo, int maximo)
{
    return wxString((wxDateTime::Today() - wxDateSpan::Days(Entre(minimo, maximo))).FormatISODate()).utf8_string();
}

wxString ClassPovoar::Digitos(int quantidade)
{
    wxString texto;
    while (quantidade-- > 0) {
        texto += wxString::Format("%d", Entre(0, 9));
    }
    return texto;
}

const wxString& ClassPovoar::Um(const Textos& opcoes)
{
    return opcoes[Entre(0, static_cast<int>(opcoes.size()) - 1)];
}

ClassPovoar::Textos ClassPovoar::Embaralhar(Textos opcoes)
{
    std::shuffle(opcoes.begin(), opcoes.end(), sorteio);
    return opcoes;
}

// Acrescenta um digito verificador, com os pesos de 2 ate "maximo", da direita para a esquerda.
static void PorDigito(wxString& texto, int maximo)
{
    int soma = 0, peso = 2;
    for (size_t i = texto.length(); i-- > 0;) {
        soma += (texto[i].GetValue() - '0') * peso;
        peso = peso == maximo ? 2 : peso + 1;
    }
    const int resto = soma % 11;
    texto += wxString::Format("%d", resto < 2 ? 0 : 11 - resto);
}

std::string ClassPovoar::CPF(void)
{
    wxString cpf;
    do {
        cpf = Digitos(9);
        PorDigito(cpf, 11);
        PorDigito(cpf, 11);
    } while (Existe("pessoa", "cpf_cnpj", cpf));
    return cpf.utf8_string();
}

std::string ClassPovoar::CNPJ(void)
{
    wxString cnpj;
    do {
        cnpj = Digitos(8) + "99" + Digitos(2); // filial 99xx, para nao ser o de uma empresa de verdade
        PorDigito(cnpj, 9);
        PorDigito(cnpj, 9);
    } while (Existe("pessoa", "cpf_cnpj", cnpj));
    return cnpj.utf8_string();
}

// ---- Banco

bool ClassPovoar::Existe(const wxString& tabela, const wxString& coluna, const wxString& valor)
{
    return !database.Execute("SELECT 1 FROM " + tabela + " WHERE " + coluna + " = " + database.Escapar(valor) + " LIMIT 1").linhas.empty();
}

wxString ClassPovoar::Livre(const wxString& tabela, const wxString& coluna, const wxString& texto, const wxString& separador)
{
    wxString livre = texto;
    for (int i = 2; Existe(tabela, coluna, livre); i++) {
        livre = texto + separador + wxString::Format("%d", i);
    }
    return livre;
}

static Json Id(const DataSet& dados, const wxString& tabela)
{
    long long id = 0;
    if (dados.linhas.empty() || !dados.linhas[0][0].ToLongLong(&id)) {
        throw ERPException(wxString::Format(L"Falta na tabela \"%s\" um registro que os inventados usam.", tabela));
    }
    return id;
}

Json ClassPovoar::Procurar(const wxString& tabela, const wxString& filtro)
{
    return Id(database.Execute("SELECT id FROM " + tabela + " WHERE u_delete IS NULL AND " + filtro + " ORDER BY id LIMIT 1"), tabela);
}

Json ClassPovoar::Sortear(const wxString& tabela)
{
    long total = 0;
    database.Execute("SELECT COUNT(*) FROM " + tabela + " WHERE u_delete IS NULL").linhas[0][0].ToLong(&total);
    return Id(database.Execute(wxString::Format("SELECT id FROM %s WHERE u_delete IS NULL ORDER BY id LIMIT 1 OFFSET %d",
        tabela, Entre(0, std::max(0, static_cast<int>(total) - 1)))), tabela);
}

void ClassPovoar::Somar(const wxString& tabela, size_t quantidade)
{
    const auto total = std::find_if(totais.begin(), totais.end(), [&](const auto& item) { return item.first == tabela; });
    if (total != totais.end()) {
        total->second += static_cast<int>(quantidade);
    }
    else {
        totais.push_back({ tabela, static_cast<int>(quantidade) });
    }
}

Json ClassPovoar::Incluir(ClassCadastro& cadastro, const wxString& tabela, const Json& registro)
{
    const Json gravado = cadastro.Incluir(registro);
    Somar(tabela);
    return gravado;
}

wxString ClassPovoar::Povoar(void)
{
    totais.clear();
    ceps.clear();
    pessoas.clear();
    categorias.clear();
    marcas.clear();
    familias.clear();
    familias_tributarias.clear();
    grupos.clear();
    fornecedores.clear();
    // Nesta ordem: uns usam os outros.
    Grupos();
    Usuarios();
    CEPs();
    Categorias();
    Marcas();
    FamiliasProdutos();
    Naturezas();
    FamiliasTributarias();
    Produtos();
    Pessoas();
    Clientes();
    Fornecedores();
    Transportadoras();
    Vendedores();
    Empresas();
    Locais();
    Lotes();
    Movimentos();
    CondicoesPagamento();
    Compras();
    DevolucoesCompra();
    PedidosCompra();
    NotasFiscais();
    NumerosSemUso();
    Manifesto();
    ContasCorrentes();
    CentrosCusto();
    ContasPagarReceber();
    CaixaEBancos();
    ExtratosDoBanco();
    Remanejamentos();

    wxString resumo;
    for (const auto& total : totais) {
        resumo += wxString::Format("%s%s: %d", resumo.empty() ? "" : "\n", total.first, total.second);
    }
    return resumo;
}

// ---- Tabelas

void ClassPovoar::Grupos(void)
{
    ClassCadastro cadastro("grupo", database);
    const std::vector<std::pair<int, Textos>> opcoes = {
        { GRUPO_CLIENTE, { "Fregueses da Madrugada", L"Clientes que Só Olham", L"Turma do Fiado", L"Amigos do Desconto" } },
        { GRUPO_FORNECEDOR, { "Fornecedores de Desculpas", "Entregam Quando Der", "Os de Sempre", L"Só no Atacado" } },
        { GRUPO_PRODUTO, { L"Produtos que Ninguém Devolve", "Encalhados com Carinho", "Tralhas de Luxo", "Vende Sozinho" } },
        { GRUPO_TRANSPORTADORA, { L"Rápidos no Gatilho", "Devagar e Sempre", "Chega Ontem", "Perdidos no Trevo" } },
        { GRUPO_VENDEDOR, { "Vendem Gelo no Polo", "Bons de Papo", "Reis do Cafezinho", L"Lenda do Balcão" } },
    };
    for (const auto& opcao : opcoes) {
        Json registro = cadastro.Novo();
        registro["descricao"] = Livre("grupo", "descricao", Um(opcao.second)).utf8_string();
        registro["cadastro"] = opcao.first;
        grupos[opcao.first] = Incluir(cadastro, "grupo", registro).at("id");
    }
}

// Desabilita os menus com estas chaves.
static void Desabilitar(Json& itens, const std::set<std::string>& chaves)
{
    for (Json& item : itens) {
        if (chaves.count(item.at("chave").get<std::string>()) > 0) {
            item["habilitado"] = false;
        }
        if (item.contains("itens")) {
            Desabilitar(item["itens"], chaves);
        }
    }
}

void ClassPovoar::Usuarios(void)
{
    ClassCadastro grupo("grupo_usuario", database), usuario("usuario", database);
    const Textos nomes_grupos = Embaralhar({ "Turma do Cafezinho", L"Guardiões do Estoque", "Magos da Planilha", L"Caçadores de Boletos",
        L"Ninjas do Balcão", "Liga da Nota Fiscal", L"Plantão da Sexta-feira" });
    std::vector<std::pair<wxString, wxString>> nomes = { { "Juca do Estoque", "juca.estoque" }, { "Dona Nota Fiscal", "dona.nota" },
        { "Tonho do Caixa", "tonho.caixa" }, { "Rita Planilha", "rita.planilha" }, { "Beto Backup", "beto.backup" },
        { L"Lia Café Forte", "lia.cafe" }, { "Nelson Senha Esquecida", "nelson.senha" }, { L"Vera Só Mais Um Minuto", "vera.minuto" } };
    std::shuffle(nomes.begin(), nomes.end(), sorteio);

    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = grupo.Novo();
        registro["descricao"] = Livre("grupo_usuario", "descricao", nomes_grupos[i]).utf8_string();
        registro["menu"] = ClassMenu::Novo();
        Desabilitar(registro["menu"]["itens"], { "ferramentas", "configuracoes", "cadastros_usuarios" });
        const Json gravado = Incluir(grupo, "grupo_usuario", registro);

        // A senha e sorteada, e ninguem fica sabendo: nao pode haver um usuario com senha conhecida.
        std::random_device seguro;
        wxString senha;
        for (int j = 0; j < 6; j++) {
            senha += wxString::Format("%08x", static_cast<unsigned int>(seguro()));
        }
        registro = usuario.Novo();
        registro["nome"] = nomes[i].first.utf8_string();
        registro["login"] = Livre("usuario", "login", nomes[i].second, wxString()).utf8_string();
        registro["senha"] = senha.utf8_string();
        registro["administrador"] = false;
        registro["id_grupo_usuario"] = gravado.at("id");
        registro["menu"] = ClassMenu::Ajustes(ClassMenu::Herdar(ClassMenu::Ler(gravado.at("menu")), Json()));
        Incluir(usuario, "usuario", registro);
    }
}

void ClassPovoar::CEPs(void)
{
    ClassCadastro cadastro("cep", database);
    const Textos ruas = Embaralhar({ "Rua dos Bobos", "Avenida dos Atrasados", L"Travessa do Tropeço", L"Ladeira da Preguiça",
        "Alameda dos Boletos Vencidos", "Rua do Vizinho Barulhento", L"Praça do Quase Lá", L"Beco com Saída" });
    const Textos bairros = { "Vila Soneca", "Centro Nervoso", L"Morro do Já Volto", L"Jardim das Promoções", "Parque do Pastel" };
    for (size_t i = 0; i < QUANTIDADE; i++) {
        wxString cep;
        do {
            cep = Digitos(8);
        } while (Existe("cep", "cep", cep));
        Json registro = cadastro.Novo();
        registro["cep"] = cep.utf8_string();
        registro["rua"] = ruas[i].utf8_string();
        registro["bairro"] = Um(bairros).utf8_string();
        registro["municipio"]["id"] = Sortear("municipio");
        ceps.push_back(Incluir(cadastro, "cep", registro));
    }
}

void ClassPovoar::Categorias(void)
{
    ClassCadastro cadastro("categoria", database);
    std::vector<std::pair<wxString, Textos>> opcoes = {
        { L"Coisas do Sótão", { "Tralhas nobres", "Caixas sem etiqueta" } },
        { "Cozinha Maluca", { "Colheres tortas", "Panelas que cantam" } },
        { "Jardim Secreto", { "Gnomos", L"Regadores dramáticos" } },
        { "Papelaria Sonhadora", { "Canetas que somem", "Agendas vazias" } },
        { "Moda Duvidosa", { "Meias sem par", "Gravatas com bichinhos" } },
    };
    std::shuffle(opcoes.begin(), opcoes.end(), sorteio);
    const auto incluir = [&](const wxString& nome, const Json& pai, const wxString& caminho) {
        Json registro = cadastro.Novo();
        registro["nome"] = nome.utf8_string();
        registro["pai"]["id"] = pai;
        registro["caminho"] = caminho.utf8_string(); // como a FrameCadastroCategoria monta
        return Incluir(cadastro, "categoria", registro);
    };
    for (size_t i = 0; i < 2; i++) {
        const wxString nome = Livre("categoria", "caminho", opcoes[i].first);
        const Json acima = incluir(nome, nullptr, nome).at("id");
        for (const wxString& abaixo : opcoes[i].second) {
            categorias.push_back(incluir(abaixo, acima, nome + " > " + abaixo).at("id"));
        }
    }
}

void ClassPovoar::Marcas(void)
{
    ClassCadastro cadastro("marca", database);
    const Textos nomes = Embaralhar({ "Trambolho", "Quase Original", L"Bugiganga & Cia", L"Só Promessa", "Pechincha Real", L"Genérica Demais",
        L"Do Meu Primo", "Importada de Ontem" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("marca", "nome", nomes[i]).utf8_string();
        marcas.push_back(Incluir(cadastro, "marca", registro).at("id"));
    }
}

// Um desenho com o nome do produto, no lugar da foto.
Json ClassPovoar::Foto(const wxString& texto, bool costas)
{
    static const int LADO = 800;
    const wxColour cores[] = { wxColour(58, 110, 165), wxColour(224, 160, 48), wxColour(96, 160, 96), wxColour(176, 72, 96), wxColour(120, 96, 176) };
    wxBitmap desenho(LADO, LADO);
    {
        wxMemoryDC dc(desenho);
        dc.SetBackground(*wxWHITE_BRUSH);
        dc.Clear();
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(cores[Entre(0, 4)]));
        for (const wxRect& parte : { wxRect(200, 90, 400, 90), wxRect(120, 160, 560, 440) }) {
            dc.DrawRoundedRectangle(parte, 40);
        }
        dc.SetTextForeground(*wxWHITE);
        dc.SetFont(wxFontInfo(wxSize(0, 120)).Bold());
        dc.DrawLabel(costas ? wxString("(-_-)") : wxString("(o_o)"), wxRect(120, 160, 560, 440), wxALIGN_CENTER);
        dc.SetTextForeground(wxColour(64, 64, 64));
        dc.SetFont(wxFontInfo(wxSize(0, 34)));
        dc.DrawLabel(texto + (costas ? L"\n(visto de costas)" : L"\n(imagem meramente inventada)"), wxRect(20, 630, LADO - 40, 150), wxALIGN_CENTER);
    }
    return ClassImagem::ParaHex(desenho.ConvertToImage()).utf8_string();
}

void ClassPovoar::FamiliasProdutos(void)
{
    ClassCadastro cadastro("produto_familia", database);
    const Textos nomes = Embaralhar({ L"Camiseta que Encolhe", L"Caneca do Chefe Bravo", L"Guarda-chuva de Um Dia Só", L"Chinelo Fujão",
        "Mochila Sem Fundo", L"Boné do Tio Legal", L"Pijama de Reunião", L"Cobertor de Orelha" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("produto_familia", "nome", nomes[i]).utf8_string();
        registro["opcao_1"] = "Cor";
        registro["opcao_2"] = "Tamanho";
        registro["descricao"] = wxString(L"Produto inventado para testar o ERP. Qualquer semelhança com um de verdade é azar.").utf8_string();
        familias.push_back(Incluir(cadastro, "produto_familia", registro));
    }
}

void ClassPovoar::Naturezas(void)
{
    struct Natureza { wxString nome; const char* tipo; const char* entrada_saida; int finalidade; };
    std::vector<Natureza> opcoes = {
        { L"Venda na última hora da sexta-feira", "V", "S", 1 },
        { "Venda fiado para o cunhado", "V", "S", 1 },
        { L"Devolução do presente da sogra", "D", "E", 4 },
        { L"Devolução por arrependimento", "D", "E", 4 },
        { "Remessa para o vizinho provar", "R", "S", 1 },
        { L"Brinde para o cliente que reclamou", "R", "S", 1 },
        { L"Transferência para o quartinho do fundo", "T", "S", 1 },
    };
    std::shuffle(opcoes.begin(), opcoes.end(), sorteio);
    ClassCadastro cadastro("natureza_operacao", database);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("natureza_operacao", "nome", opcoes[i].nome).utf8_string();
        registro["tipo"] = opcoes[i].tipo;
        registro["entrada_saida"] = opcoes[i].entrada_saida;
        registro["finalidade"] = opcoes[i].finalidade;
        registro["ativo"] = true;
        Incluir(cadastro, "natureza_operacao", registro);
    }
}

void ClassPovoar::FamiliasTributarias(void)
{
    std::vector<std::pair<wxString, wxString>> opcoes = { // nome e comeco do NCM
        { "Camisetas que encolhem", "6109" }, { "Canecas lascadas", "6912" }, { "Guarda-chuvas teimosos", "6601" },
        { "Meias sem par", "6115" }, { "Cadeiras que rangem", "9401" }, { "Brinquedos barulhentos", "9503" },
        { L"Relógios atrasados", "9102" } };
    std::shuffle(opcoes.begin(), opcoes.end(), sorteio);
    const Json venda = Procurar("natureza_operacao", "tipo = 'V'");
    const Json dentro = Procurar("cfop", "codigo = '5102'"), fora = Procurar("cfop", "codigo = '6102'");
    const Json classificacao = Procurar("cclasstrib", "codigo = '000001'");

    ClassCadastro cadastro("familia_tributaria", database);
    const Json::json_pointer regras("/regras");
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("familia_tributaria", "nome", opcoes[i].first).utf8_string();
        registro["ncm"]["id"] = Procurar("ncm", "codigo LIKE '" + opcoes[i].second + "%'");
        registro["origem_tipo"] = "R";
        registro["origem"] = 0;
        for (const bool no_estado : { true, false }) { // revenda no Simples Nacional
            Json regra = cadastro.NovoItem(regras);
            regra["vigencia_inicio"] = "2026-01-01";
            regra["natureza"]["id"] = venda;
            regra["regime"] = "S";
            regra["destino"] = no_estado ? "D" : "F";
            regra["destinatario"] = "T";
            regra["cfop"]["id"] = no_estado ? dentro : fora;
            regra["csosn"] = "102";
            regra["icms"]["mod_bc"] = 3;
            regra["icms"]["deduz_deson"] = false;
            regra["st"]["mod_bc_st"] = 4;
            regra["federais"]["cst_pis"] = "49";
            regra["federais"]["cst_cofins"] = "49";
            regra["reforma"]["cclasstrib"]["id"] = classificacao;
            regra["reforma"]["ativ_sn"] = "01";
            registro[regras].push_back(regra);
        }
        familias_tributarias.push_back(Incluir(cadastro, "familia_tributaria", registro).at("id"));
        Somar("familia_tributaria_regra", registro[regras].size());
    }
}

Json ClassPovoar::NovoProduto(ClassCadastro& cadastro, const wxString& nome, const char* tipo, const wxString& unidade)
{
    wxString sku;
    do {
        sku = SemAcentos(nome).Upper().BeforeFirst(' ').Left(8) + "-" + Digitos(5);
    } while (Existe("produto", "sku", sku));
    Json registro = cadastro.Novo();
    registro["sku"] = sku.utf8_string();
    registro["nome"] = nome.utf8_string();
    registro["tipo"] = tipo;
    registro["unidade"]["id"] = Procurar("unidade", "sigla = " + database.Escapar(unidade));
    registro["categoria"]["id"] = categorias[Entre(0, static_cast<int>(categorias.size()) - 1)];
    registro["id_grupo"] = grupos[GRUPO_PRODUTO];
    registro["marca"]["id"] = marcas[Entre(0, static_cast<int>(marcas.size()) - 1)];
    registro["motivo_sem_gtin"] = "O"; // um GTIN inventado poderia ser o de um produto de verdade
    registro["codigo_barras"] = ("TESTE" + Digitos(8)).utf8_string();
    registro["controle_lote"] = "N";
    const Decimal custo = Decimal::DoJson(Valor(1, 50)), markup = Decimal(Entre(20, 150));
    registro["preco"]["preco_custo"] = custo.Json();
    registro["preco"]["markup"] = markup.Json();
    registro["preco"]["preco_venda"] = ClassPreco::Venda(custo, markup).Json();
    registro["preco"]["ao_atualizar_custo"] = Um({ "V", "M", "N" }).utf8_string();
    registro["fiscal"]["familia_tributaria"]["id"] = familias_tributarias[Entre(0, static_cast<int>(familias_tributarias.size()) - 1)];
    return registro;
}

Json ClassPovoar::IncluirProduto(ClassCadastro& cadastro, const Json& registro)
{
    const Json gravado = cadastro.Incluir(registro, [&](const Json& novo) { ClassPreco(database).Registrar(cadastro.Chave(novo)); });
    Somar("produto");
    Somar("produto_preco_historico");
    return gravado;
}

void ClassPovoar::Produtos(void)
{
    ClassCadastro cadastro("produto", database);
    const Textos cores = Embaralhar({ "Azul Segunda-feira", "Verde Alface", "Amarelo Gema", "Cinza Boleto", "Roxo de Raiva", "Rosa Chiclete" });
    const Textos ditos = Embaralhar({ L"Funciona melhor nos dias ímpares.", L"Acompanha manual em branco.", L"Não acompanha arrependimento.",
        "Testado por dois cunhados.", L"Se quebrar, vira decoração." });
    Textos chaves; // dos comuns, para os kits
    const auto item_de = [&](const char* lista, const char* campo, const wxString& id) {
        Json item = cadastro.NovoItem(Json::json_pointer(lista));
        item[campo]["id"] = Json::parse(id.utf8_string());
        return item;
    };

    for (size_t i = 0; i < QUANTIDADE; i++) { // um de cada familia, com a cor e o tamanho que ela pede
        const wxString tamanho = Um({ "P", "M", "G", "GG" });
        Json registro = NovoProduto(cadastro, TextoDoJson(familias[i].at("nome")) + " " + cores[i] + " " + tamanho, "P", "UN");
        registro["familia"]["id"] = familias[i].at("id");
        for (const auto& opcao : std::vector<std::pair<const char*, wxString>>{ { "Cor", cores[i] }, { "Tamanho", tamanho } }) {
            Json atributo = cadastro.NovoItem(Json::json_pointer("/atributos"));
            atributo["nome"] = opcao.first;
            atributo["valor"] = opcao.second.utf8_string();
            registro["atributos"].push_back(atributo);
        }
        for (const char* medida : { "emb_altura", "emb_largura", "emb_comprimento" }) {
            registro["medidas"][medida] = Entre(5, 40);
        }
        registro["medidas"]["emb_peso"] = Entre(100, 2000);
        registro["anuncio"]["descricao"] = ditos[i].utf8_string();
        registro["anuncio"]["garantia_tipo"] = "V";
        registro["anuncio"]["garantia_prazo"] = Entre(7, 90);
        registro["anuncio"]["garantia_unidade"] = "D";
        Json caixa = cadastro.NovoItem(Json::json_pointer("/embalagens"));
        caixa["unidade"]["id"] = Procurar("unidade", "sigla = 'CX'");
        caixa["fator"] = Entre(2, 24);
        caixa["codigo_barras"] = ("TESTE" + Digitos(8)).utf8_string();
        caixa["ativo"] = true;
        registro["embalagens"].push_back(caixa);
        for (int posicao = 1; posicao <= 2; posicao++) {
            Json foto = cadastro.NovoItem(Json::json_pointer("/fotos"));
            foto["posicao"] = posicao;
            foto["descricao"] = posicao == 1 ? "Frente" : "Costas";
            foto["arquivo"] = Foto(TextoDoJson(registro["nome"]), posicao == 2);
            registro["fotos"].push_back(foto);
        }
        const Json gravado = IncluirProduto(cadastro, registro);
        sem_lote.push_back(gravado.at("id"));
        chaves.push_back(cadastro.Chave(gravado));
        Somar("produto_foto", 2);
        Somar("produto_atributo", 2);
        Somar("produto_embalagem");
    }

    Textos ingredientes;
    for (const wxString& nome : { wxString(L"Limão Azedo Demais"), wxString("Gelo Quase Derretido"), wxString(L"Farinha de Procedência Duvidosa"),
            wxString("Queijo que Range"), wxString(L"Açúcar da Vizinha") }) {
        Json registro = NovoProduto(cadastro, nome, "I", "KG");
        registro["controle_lote"] = "V"; // sao de comer
        const Json gravado = IncluirProduto(cadastro, registro);
        com_lote.push_back(gravado.at("id"));
        ingredientes.push_back(cadastro.Chave(gravado));
    }
    {
        Json registro = NovoProduto(cadastro, Um({ L"Cafezinho das Visitas", L"Papel que Some da Impressora", L"Detergente Comunitário" }), "P", "UN");
        registro["nao_controla_estoque"] = true;
        sem_controle = IncluirProduto(cadastro, registro).at("id");
    }
    const Textos compostos = Embaralhar({ L"Caipirinha sem Álcool e sem Graça", "Pastel de Vento Premium", L"Suco de Nuvem", L"Pão de Queijo sem Queijo" });
    for (size_t i = 0; i < 3; i++) {
        Json registro = NovoProduto(cadastro, compostos[i], "C", "UN");
        for (size_t j = 0; j < 2; j++) {
            Json item = item_de("/composicao", "ingrediente", ingredientes[i + j]);
            item["quantidade"] = Entre(1, 20) / 100.0;
            registro["composicao"].push_back(item);
        }
        IncluirProduto(cadastro, registro);
        Somar("produto_composicao", 2);
    }
    const Textos kits = Embaralhar({ L"Kit Sobrevivência à Segunda-feira", "Kit Presente de Amigo Secreto", L"Kit Mudança às Pressas", "Kit Visita da Sogra" });
    for (size_t i = 0; i < 3; i++) {
        Json registro = NovoProduto(cadastro, kits[i], "K", "KIT");
        registro["motivo_sem_gtin"] = "K";
        for (size_t j = 0; j < 2; j++) {
            Json item = item_de("/kit", "componente", chaves[i + j]);
            item["posicao"] = j + 1;
            item["quantidade"] = Entre(1, 3);
            item["percentual_nota"] = j == 0 ? 60 : 40;
            registro["kit"].push_back(item);
        }
        IncluirProduto(cadastro, registro);
        Somar("produto_kit", 2);
    }
}

void ClassPovoar::PreencherPessoa(ClassCadastro& cadastro, Json& registro, const wxString& nome, const wxString& fantasia, bool juridica)
{
    registro["nome"] = nome.utf8_string();
    registro["fantasia"] = fantasia.utf8_string();
    registro["cpf_cnpj"] = juridica ? CNPJ() : CPF();
    registro["indicador_ie"] = juridica ? 2 : 9; // isento ou nao contribuinte
    if (!juridica) {
        registro["rg_ie"] = Digitos(9).utf8_string();
    }
    registro["nascimento"] = Data(1950, 2005);

    const Json& cep = ceps[Entre(0, static_cast<int>(ceps.size()) - 1)];
    Json endereco = cadastro.NovoItem(Json::json_pointer("/enderecos"));
    for (const char* campo : { "cep", "rua", "bairro", "municipio" }) {
        endereco[campo] = cep.at(campo);
    }
    endereco["numero"] = Entre(0, 9) == 0 ? std::string("0") : std::to_string(Entre(1, 2000));
    endereco["complemento"] = Um({ "", "Fundos", L"Portão azul", "Em cima da padaria", L"Bata palmas" }).utf8_string();
    endereco["padrao"] = true;
    registro["enderecos"].push_back(endereco);

    Json telefone = cadastro.NovoItem(Json::json_pointer("/telefones"));
    telefone["descricao"] = Um({ "Celular", "Recado com a vizinha", L"Só depois das 10" }).utf8_string();
    telefone["numero"] = (wxString::Format("%d", Entre(11, 19)) + "90000" + Digitos(4)).utf8_string();
    telefone["padrao"] = true;
    registro["telefones"].push_back(telefone);

    wxString endereco_email = SemAcentos(nome).Lower();
    for (const char* sinal : { " ", ".", "&", ",", "-" }) {
        endereco_email.Replace(sinal, "");
    }
    Json email = cadastro.NovoItem(Json::json_pointer("/emails"));
    email["descricao"] = "Principal";
    email["email"] = (endereco_email + "@example.com").utf8_string(); // dominio reservado para exemplos
    email["padrao"] = true;
    registro["emails"].push_back(email);

    const std::vector<std::pair<wxString, int>> lancamentos = { { L"Fiado do pão de queijo", -1 }, { "Pagamento em moedas de 5 centavos", 1 },
        { L"Juros da rapadura", -1 }, { "Vaquinha do bolo", 1 }, { "Aposta perdida", -1 }, { "Troco esquecido", 1 } };
    for (int i = 0; i < 2; i++) {
        const auto& lancamento = lancamentos[Entre(0, static_cast<int>(lancamentos.size()) - 1)];
        Json conta = cadastro.NovoItem(Json::json_pointer("/conta_corrente"));
        conta["data"] = Data(2026, 2026);
        conta["historico"] = lancamento.first.utf8_string();
        conta["valor"] = Valor(1, 500) * lancamento.second; // debito e negativo
        registro["conta_corrente"].push_back(conta);
    }
}

Json ClassPovoar::IncluirPessoa(ClassCadastro& cadastro, const wxString& tabela, const Json& registro)
{
    const Json gravado = Incluir(cadastro, tabela, registro);
    if (tabela != "pessoa") {
        Somar("pessoa");
    }
    for (const char* lista : { "enderecos", "telefones", "emails", "conta_corrente" }) {
        const wxString nome = wxString(lista) == "enderecos" ? "endereco" : wxString(lista) == "telefones" ? "telefone" :
            wxString(lista) == "emails" ? "email" : "conta_corrente";
        Somar("pessoa_" + nome, registro.at(lista).size());
    }
    return gravado;
}

void ClassPovoar::Pessoas(void)
{
    ClassCadastro cadastro("pessoa", database);
    const Textos nomes = Embaralhar(NOMES);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + " " + Um(SOBRENOMES), wxString(), false);
        pessoas.push_back(IncluirPessoa(cadastro, "pessoa", registro));
    }
}

void ClassPovoar::Clientes(void)
{
    ClassCadastro cadastro("cliente", database);
    const Textos nomes = Embaralhar(NOMES);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + " " + Um(SOBRENOMES), wxString(), false);
        registro["id_grupo"] = grupos[GRUPO_CLIENTE];
        registro["restricoes"] = Entre(1, 5) == 1 ? "B" : "L";
        registro["ativo"] = true;
        registro["consumidor_final"] = true;
        registro["credito"]["limite_credito"] = Valor(100, 5000);
        registro["credito"]["data_limite_credito"] = Data(2027, 2028);
        registro["credito"]["renda"] = Valor(1500, 15000);
        Json dependente = cadastro.NovoItem(Json::json_pointer("/dependentes"));
        dependente["pessoa"]["id"] = pessoas[i].at("id");
        dependente["parentesco"] = Um({ "Cunhado folgado", "Prima distante", "Sogra", L"Afilhado", "Vizinho de porta" }).utf8_string();
        registro["dependentes"].push_back(dependente);
        IncluirPessoa(cadastro, "cliente", registro);
        Somar("cliente_dependente");
    }
}

void ClassPovoar::Fornecedores(void)
{
    ClassCadastro cadastro("fornecedor", database);
    const Textos nomes = Embaralhar({ "Parafusos Perdidos", L"Fábrica de Nuvens", "Queijos e Queixas", "Tijolo por Tijolo",
        L"Lâmpadas do Gênio", L"Embrulhos Misteriosos", "Tecidos Amassados", L"Café Requentado" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + Um({ " Ltda", " S.A.", " e Filhos Ltda", " e Cunhados Ltda" }), nomes[i], true);
        registro["id_grupo"] = grupos[GRUPO_FORNECEDOR];
        registro["site"] = "www.example.com";
        fornecedores.push_back(IncluirPessoa(cadastro, "fornecedor", registro).at("id"));
    }
}

void ClassPovoar::Transportadoras(void)
{
    ClassCadastro cadastro("transportadora", database);
    const Textos nomes = Embaralhar({ "Tartaruga Veloz", L"Lesma Turbinada", "Mula sem Freio", "Buraco na Pista", L"Atalho Errado",
        L"Jacaré na Banguela", L"Pneu Careca" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + Um({ " Transportes Ltda", L" Logística Ltda", " Cargas S.A." }), nomes[i], true);
        registro["rntrc"] = Digitos(8).utf8_string();
        registro["id_grupo"] = grupos[GRUPO_TRANSPORTADORA];
        registro["site"] = "www.example.com";
        IncluirPessoa(cadastro, "transportadora", registro);
    }
}

void ClassPovoar::Vendedores(void)
{
    ClassCadastro cadastro("vendedor", database);
    const Textos nomes = Embaralhar(NOMES);
    const Textos apelidos = { L"Lábia de Ouro", L"Só Mais Um", "Leva Dois", L"Fecha Negócio", L"Conversa Mole" };
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + " " + Um(SOBRENOMES), apelidos[i], false);
        registro["id_grupo"] = grupos[GRUPO_VENDEDOR];
        registro["comissao"] = Valor(1, 10);
        IncluirPessoa(cadastro, "vendedor", registro);
    }
}

void ClassPovoar::Empresas(void)
{
    ClassCadastro cadastro("empresa", database);
    const Textos nomes = Embaralhar({ L"Império do Cacareco", "Cantinho do Exagero", L"Armazém do Outro Mundo", "Loja da Esquina Redonda",
        L"Secos, Molhados e Úmidos", "Bazar do Imprevisto", "Tem de Tudo, Menos Troco" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        PreencherPessoa(cadastro, registro, nomes[i] + " Ltda", nomes[i], true);
        registro["inscricao_municipal"] = Digitos(6).utf8_string();
        registro["matriz_filial"] = "M";
        registro["cnae"]["id"] = Sortear("cnae");
        Json& fiscal = registro["fiscal"];
        fiscal["crt"] = 1; // Simples Nacional
        Json& emissao = registro["emissao"];
        emissao["utiliza_nfe"] = false;
        emissao["serie_nfe"] = 1;
        emissao["homologacao"] = true; // nota sem valor fiscal
        emissao["utiliza_nfce"] = false;
        emissao["serie_nfce"] = 1;
        emissao["bobina"] = 80;

        Json simples = cadastro.NovoItem(Json::json_pointer("/fiscal/simples"));
        simples["competencia"] = wxDateTime::Today().SetDay(1).FormatISODate().utf8_string();
        simples["ativ_sn"] = "01";
        simples["aliq_cred_icms"] = Valor(1, 3);
        fiscal["simples"].push_back(simples);
        Json ie_st = cadastro.NovoItem(Json::json_pointer("/fiscal/ie_st"));
        ie_st["uf"] = Um({ "SP", "RJ", "MG", "PR", "BA" }).utf8_string();
        ie_st["ie"] = Digitos(9).utf8_string();
        fiscal["ie_st"].push_back(ie_st);

        empresas.push_back(IncluirPessoa(cadastro, "empresa", registro).at("id"));
        Somar("empresa_simples");
        Somar("empresa_ie_st");
    }
}

// ---- Estoque

void ClassPovoar::Locais(void)
{
    ClassCadastro cadastro("local_estoque", database);
    const Textos nomes = Embaralhar({ L"Depósito da Garagem", "Loja da Frente", "Loja dos Fundos", L"Quartinho da Bagunça", L"Embaixo da Escada",
        L"Prateleira que Ninguém Alcança", L"Porão Assombrado" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("local_estoque", "nome", nomes[i]).utf8_string();
        registro["empresa"]["id"] = empresas[i];
        registro["tipo"] = "P";
        registro["ativo"] = true;
        locais.push_back(Incluir(cadastro, "local_estoque", registro).at("id"));
    }
}

void ClassPovoar::Lotes(void)
{
    ClassCadastro cadastro("produto_lote", database);
    for (size_t i = 0; i < com_lote.size(); i++) {
        Json registro = cadastro.Novo();
        registro["produto"]["id"] = com_lote[i];
        registro["lote"] = ("LT" + Digitos(5)).utf8_string();
        registro["fabricacao"] = DiasAtras(60, 90);
        registro["validade"] = i == 0 ? DiasAtras(1, 10) : DiasAtras(-300, -20); // o primeiro ja venceu
        lotes.push_back(Incluir(cadastro, "produto_lote", registro).at("id"));
    }
}

// Cada produto entra em um local; depois, parte sai, parte vai para outro local e o inventario acerta.
void ClassPovoar::Movimentos(void)
{
    ClassCadastro cadastro("produto_estoque", database);
    ClassEstoque estoque(database);
    const auto lancar = [&](const char* tipo, const wxString& historico, const Json& produto, const Json& lote, size_t local, double quantidade,
            const std::string& data) {
        Json registro = cadastro.Novo();
        registro["data"] = data;
        registro["tipo"] = tipo;
        registro["historico"] = historico.utf8_string();
        registro["produto"]["id"] = produto;
        registro["lote"]["id"] = lote;
        registro["local"]["id"] = locais[local];
        registro["quantidade"] = quantidade;
        if (*tipo == 'E') {
            registro["custo_unitario"] = Valor(1, 50);
        }
        if (*tipo == 'T') {
            registro["destino"]["id"] = locais[(local + 1) % locais.size()];
            Somar("produto_estoque"); // a entrada no destino
        }
        cadastro.Incluir(registro, [&](const Json& gravado) { estoque.AcertarTransferencia(cadastro.Chave(gravado)); });
        Somar("produto_estoque");
    };
    const auto movimentar = [&](const Json& produto, const Json& lote, size_t local) {
        lancar("E", Um({ "Compra na feira", L"Caiu do caminhão, mas com nota", L"Achado no fundo do armário" }), produto, lote, local, Entre(20, 60), DiasAtras(20, 40));
        lancar("S", Um({ "Venda no grito", L"Amostra que não voltou", "Lanche da equipe" }), produto, lote, local, -Entre(1, 8), DiasAtras(10, 19));
        lancar("T", Um({ L"Mudança de ares", L"Faltou espaço" }), produto, lote, local, -Entre(1, 8), DiasAtras(5, 9));
        lancar("A", Um({ L"Contagem do estagiário", L"Sumiu e ninguém viu" }), produto, lote, local, -1, DiasAtras(0, 4));
    };
    for (size_t i = 0; i < sem_lote.size(); i++) {
        movimentar(sem_lote[i], nullptr, i / 2 % locais.size()); // de dois em dois no mesmo local, para dar para montar os kits
    }
    for (size_t i = 0; i < com_lote.size(); i++) {
        movimentar(com_lote[i], lotes[i], i / 2 % locais.size());
    }
}

// Uma de cada fornecedor: o primeiro item e um produto em caixas, o segundo tem lote e o terceiro so entra no valor. Metade
// fica efetivada.
void ClassPovoar::Compras(void)
{
    ClassCadastro cadastro("compra", database);
    ClassCompra compra(database);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["situacao"] = "D";
        registro["modelo"] = i == 0 ? "00" : "01"; // sem a chave, que seria a de uma nota de verdade
        if (i > 0) {
            registro["serie"] = "1";
            registro["numero"] = Entre(1000, 99999);
        }
        registro["empresa"]["id"] = empresas[i];
        registro["fornecedor"]["id"] = fornecedores[i];
        registro["data_emissao"] = DiasAtras(6, 15);
        registro["data_entrada"] = DiasAtras(0, 5);
        registro["local"]["id"] = locais[i];
        registro["observacao"] = Um({ L"Veio com um bilhete de desculpas.", "O entregador pediu um copo d'água.", "Faltou a tampa de uma caixa." }).utf8_string();
        const auto incluir = [&](const Json& produto, const char* unidade, int fator) {
            Json item = cadastro.NovoItem(Json::json_pointer("/itens"));
            const auto dados = compra.DadosDoProduto(TextoDoJson(produto));
            item["posicao"] = registro["itens"].size() + 1;
            item["codigo_fornecedor"] = Digitos(6).utf8_string();
            item["unidade"] = unidade;
            item["produto"]["id"] = produto;
            item["descricao"] = dados->nome.Upper().utf8_string();
            item["ncm"] = dados->ncm.utf8_string();
            item["quantidade"] = Entre(1, 12);
            item["valor_unitario"] = Valor(5, 90);
            item["fator"] = fator;
            item["atualiza_custo"] = true;
            registro["itens"].push_back(item);
            return registro["itens"].size() - 1;
        };
        incluir(sem_lote[i], "CX", 12);
        const size_t com = incluir(com_lote[i], "KG", 1);
        Json lote = { { "lote", ("LT" + Digitos(5)).utf8_string() }, { "fabricacao", DiasAtras(20, 40) }, { "validade", DiasAtras(-300, -60) },
            { "quantidade", registro["itens"][com]["quantidade"] } };
        registro["itens"][com]["lotes"].push_back(lote);
        incluir(sem_controle, "UN", 1);
        registro["valores"]["v_frete"] = Valor(10, 60);
        ClassCompra::MudouNaNota(registro, Json::json_pointer("/valores/v_frete"));
        compra.Calcular(registro);
        registro["financeiro"]["gera_financeiro"] = true;
        registro["financeiro"]["forma_pagamento"]["id"] = Sortear("forma_pagamento");
        registro["financeiro"]["plano_contas"]["id"] = Procurar("plano_contas", "codigo = '4.2.02.001'");
        const Json condicao = Sortear("condicao_pagamento");
        registro["financeiro"]["condicao_pagamento"]["id"] = condicao;
        const std::vector<ClassParcelas::Parcela> parcelas = ClassParcelas::Gerar(Decimal::DoJson(registro["valores"]["v_total"]), TextoDoJson(registro["data_emissao"]),
            ClassParcelas::Ler(database, TextoDoJson(condicao)));
        for (const ClassParcelas::Parcela& parcela : parcelas) {
            Json item = cadastro.NovoItem(Json::json_pointer("/financeiro/parcelas"));
            item["data_vencimento"] = parcela.vencimento.utf8_string();
            item["valor"] = parcela.valor.Json();
            registro["financeiro"]["parcelas"].push_back(item);
        }
        compra.Conferir(registro);
        const Json gravada = cadastro.Incluir(registro, [&](const Json& gravado) { compra.GravarLigacoes(gravado); });
        if (i == 1 || i == QUANTIDADE - 1) { // uma conferida, com o que faltou, e uma no meio da contagem
            ClassConferenciaCompra conferencia(database);
            const wxString id = cadastro.Chave(gravada);
            conferencia.Liberar(id, false);
            const auto contar = [&](const Json& item, const wxString& numero, const wxString& validade, int a_menos) {
                ClassConferenciaCompra::Leitura leitura;
                leitura.produto = TextoDoJson(item.at("produto").at("id"));
                leitura.codigo = leitura.produto;
                leitura.lote = numero;
                leitura.validade = validade;
                leitura.quantidade = Decimal::DoJson(item.at("quantidade_estoque")) - Decimal(a_menos);
                conferencia.Registrar(id, leitura);
                Somar("compra_conferencia");
            };
            contar(gravada.at("itens")[0], wxString(), wxString(), 2);
            if (i == 1) {
                contar(gravada.at("itens")[1], TextoDoJson(lote.at("lote")), TextoDoJson(lote.at("validade")), 0);
                Somar("compra_diferenca", conferencia.Concluir(id).size());
            }
        }
        else if (i % 2 == 0) {
            ClassEfetivacaoCompra efetivacao(database);
            const ClassEfetivacaoCompra::Previa previa = efetivacao.Preparar(cadastro.Chave(gravada));
            efetivacao.Efetivar(previa);
            Somar("produto_estoque", previa.movimentos);
            Somar("produto_lote");
            Somar("movimento_financeiro", parcelas.size());
        }
        Somar("compra");
        Somar("compra_item", 3);
        Somar("compra_parcela", parcelas.size());
        Somar("fornecedor_produto", 3);
    }
}

// Depois das compras, para ter o ultimo preco. O primeiro item chega em duas partes.
void ClassPovoar::PedidosCompra(void)
{
    ClassCadastro cadastro("pedido_compra", database);
    ClassPedidoCompra pedido(database);
    ClassCompra compra(database);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["empresa"]["id"] = empresas[i];
        registro["fornecedor"]["id"] = fornecedores[i];
        registro["local"]["id"] = locais[i];
        registro["data_pedido"] = DiasAtras(0, 8);
        registro["data_entrega"] = DiasAtras(-20, -5);
        registro["obs_fornecedor"] = Um({ L"Entregar pela manhã.", "Avisar antes de sair.", "Mandar a proposta assinada." }).utf8_string();
        const auto incluir = [&](const Json& produto, const char* unidade, int fator) {
            Json item = cadastro.NovoItem(Json::json_pointer("/itens"));
            item["posicao"] = registro["itens"].size() + 1;
            item["unidade"] = unidade;
            item["produto"]["id"] = produto;
            item["descricao"] = compra.DadosDoProduto(TextoDoJson(produto))->nome.Upper().utf8_string();
            item["quantidade"] = 2 * Entre(1, 10);
            item["valor_unitario"] = Valor(5, 90);
            item["fator"] = fator;
            registro["itens"].push_back(item);
        };
        incluir(sem_lote[i], "CX", 12);
        incluir(com_lote[i], "KG", 1);
        Json& primeiro = registro["itens"][0];
        for (const auto& dias : { std::make_pair(-15, -5), std::make_pair(-40, -30) }) {
            primeiro["entregas"].push_back({ { "data", DiasAtras(dias.first, dias.second) }, { "quantidade", primeiro["quantidade"].get<int>() / 2 } });
        }
        registro["valores"]["v_frete"] = Valor(10, 60);
        ClassPedidoCompra::Rateio().MudouNoTotal(registro, Json::json_pointer("/valores/v_frete"));
        ClassPedidoCompra::Calcular(registro);
        registro["financeiro"]["forma_pagamento"]["id"] = Sortear("forma_pagamento");
        registro["financeiro"]["condicao_pagamento"]["id"] = Sortear("condicao_pagamento");
        registro["financeiro"]["plano_contas"]["id"] = Procurar("plano_contas", "codigo = '4.2.02.001'");
        pedido.Conferir(registro);
        const wxString id = cadastro.Chave(cadastro.Incluir(registro));
        Somar("pedido_compra");
        Somar("pedido_compra_item", registro["itens"].size());
        if (i == 0) {
            continue; // em digitacao
        }
        ClassControlePedido controle(database);
        ClassDocumentoPedido(database, id).MarcarEnviado();
        Somar("pedido_compra_evento");
        const Json enviado = cadastro.Ler(id);
        if (i != 3) { // o 3 e cancelado inteiro
            ClassAdiantamento(database).Lancar(id, Decimal(Entre(5, 20)), TextoDoJson(DiasAtras(-5, 0)));
            Somar("movimento_financeiro");
        }
        if (i == 1) {
            controle.Confirmar(enviado, { TextoDoJson(DiasAtras(0, 0)), "PV-" + id, TextoDoJson(DiasAtras(-30, -10)) });
            Somar("pedido_compra_evento");
            ReceberPedido(id, true);
        }
        else if (i == 2) { // um item, ou o pedido
            controle.Cancelar(enviado, { 1 }, L"O fornecedor não tem mais.");
            Somar("pedido_compra_evento");
        }
        else if (i == 3) {
            controle.Cancelar(enviado, { 0, 1 }, "Foi comprado de outro fornecedor.");
            Somar("pedido_compra_evento");
        }
        else if (i == 4) {
            ReceberPedido(id, false);
        }
    }
}

// Metade do pedido, ja no estoque, ou ele inteiro, ainda em digitacao.
void ClassPovoar::ReceberPedido(const wxString& pedido, bool efetivar)
{
    ClassCadastro cadastro("compra", database);
    ClassCompra compra(database);
    ClassRecebimentoPedido recebimento(database);
    Json registro = recebimento.Entrada(cadastro, pedido);
    registro["modelo"] = "01";
    registro["serie"] = "1";
    registro["numero"] = Entre(1000, 99999);
    registro["data_emissao"] = DiasAtras(0, 0);
    registro["data_entrada"] = DiasAtras(0, 0);
    registro["financeiro"]["gera_financeiro"] = false;
    for (Json& item : registro["itens"]) {
        if (efetivar) {
            item["quantidade"] = (Decimal::DoJson(item["quantidade"]) / Decimal(2)).Json();
            item["valor_total"] = nullptr;
        }
    }
    compra.Calcular(registro);
    recebimento.Acertar(registro);
    for (Json& item : registro["itens"]) {
        if (compra.ControleDoProduto(TextoDoJson(item["produto"]["id"])).lote != "N") {
            item["lotes"].push_back({ { "lote", ("LT" + Digitos(5)).utf8_string() }, { "fabricacao", DiasAtras(20, 40) }, { "validade", DiasAtras(-300, -60) },
                { "quantidade", item["quantidade_estoque"] } });
            Somar("produto_lote", efetivar);
        }
    }
    compra.Conferir(registro);
    recebimento.Conferir(registro);
    const Json gravada = cadastro.Incluir(registro, [&](const Json& gravado) { recebimento.Gravar(gravado, registro); });
    Somar("compra");
    Somar("compra_item", gravada.at("itens").size());
    Somar("compra_item_pedido", gravada.at("itens").size());
    if (efetivar) {
        ClassEfetivacaoCompra efetivacao(database);
        const ClassEfetivacaoCompra::Previa previa = efetivacao.Preparar(cadastro.Chave(gravada));
        efetivacao.Efetivar(previa);
        Somar("produto_estoque", previa.movimentos);
    }
}

// Uma inteira, outra de uma parte, e o resto desta ainda em digitacao.
void ClassPovoar::DevolucoesCompra(void)
{
    static const size_t TOTAL = 3;
    ClassCadastro cadastro("devolucao_compra", database);
    ClassDevolucaoCompra devolucao(database);
    const DataSet compras = database.Execute("SELECT id FROM compra WHERE u_delete IS NULL AND situacao = 'E' ORDER BY id DESC LIMIT 2");
    for (size_t i = 0; i < TOTAL && !compras.linhas.empty(); i++) {
        Json registro = devolucao.Comecar(cadastro, compras.linhas[std::min(i, compras.linhas.size() - 1)][0]);
        if (i != 1) {
            devolucao.DevolverTudo(registro);
        }
        else {
            Json& item = registro["itens"][0];
            item["quantidade"] = 1;
            devolucao.DividirLotes(item);
            devolucao.Calcular(registro);
        }
        for (Json& item : registro.at("itens")) {
            item["repor"] = item.at("pedido") != "";
        }
        devolucao.Distribuir(registro);
        registro["motivo"] = Um({ "Veio com defeito.", L"O fornecedor mandou a cor errada.", "Foi comprado a mais." }).utf8_string();
        registro["financeiro"]["vencimento"] = DiasAtras(-40, -20);
        devolucao.Enxugar(registro);
        devolucao.Conferir(registro);
        const Json gravada = cadastro.Incluir(registro);
        Somar("devolucao_compra");
        Somar("devolucao_compra_item", gravada.at("itens").size());
        Somar("devolucao_compra_abatimento", gravada.at("financeiro").at("abatimentos").size());
        if (i + 1 < TOTAL) {
            const ClassDevolucaoCompra::Previa previa = devolucao.Preparar(cadastro.Chave(gravada));
            devolucao.Efetivar(previa);
            Somar("produto_estoque", previa.movimentos);
            Somar("movimento_financeiro", Decimal::DoJson(previa.devolucao.at("financeiro").at("v_receber")).Sinal() > 0);
        }
    }
}

// ---- Notas fiscais

void ClassPovoar::NotasFiscais(void)
{
    ClassCadastro cadastro("nota_fiscal", database);
    ClassNotaFiscal regras(database);
    const auto por = [](Json& onde, const ClassNotaFiscal::Valores& valores) { // nos lookups, basta o id
        for (const auto& valor : valores) {
            Json& campo = onde[valor.first];
            (campo.is_object() ? campo["id"] : campo) = valor.second;
        }
    };
    const Json natureza = Procurar("natureza_operacao", "tipo = 'V'");
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json nota = cadastro.Novo();
        nota["modelo"] = i % 2 ? 65 : 55;
        nota["empresa"]["id"] = empresas[i];
        nota["natureza"]["id"] = natureza;
        nota["cliente"]["id"] = pessoas[i].at("id");
        nota["data_emissao"] = DiasAtras(0, 10);
        por(nota, regras.DaPessoa(TextoDoJson(pessoas[i].at("id"))));
        if (i == 0) {
            nota["entrega"]["outro"] = true;
            for (const char* campo : { "cpf_cnpj", "nome", "cep", "bairro", "municipio" }) {
                nota["entrega"][campo] = nota["destinatario"][campo];
            }
            nota["entrega"]["rua"] = "Beco do Vizinho Prestativo";
            nota["entrega"]["numero"] = "13";
        }
        for (int j = 0; j < 2; j++) {
            const Json& produto = sem_lote[(i + j) % sem_lote.size()];
            Json item = cadastro.NovoItem(Json::json_pointer("/itens"));
            item["posicao"] = j + 1;
            item["produto"]["id"] = produto;
            por(item, regras.DoProduto(TextoDoJson(produto)));
            item["quantidade"] = Entre(1, 5);
            item["compoe_total"] = true;
            nota["itens"].push_back(item);
        }
        nota["transporte"]["mod_frete"] = 0;
        nota["transporte"]["frete_nota"] = Valor(5, 30);
        Json volume = cadastro.NovoItem(Json::json_pointer("/transporte/volumes"));
        volume["quantidade"] = 1;
        volume["especie"] = Um({ "Caixa amassada", "Sacola reciclada", "Pacote suspeito" }).utf8_string();
        nota["transporte"]["volumes"].push_back(volume);
        nota["observacoes"]["complementar"] = Um({ L"Conferir antes de reclamar.", L"Entregar ao vizinho, se ninguém atender." }).utf8_string();
        regras.Calcular(nota);
        Json pagamento = cadastro.NovoItem(Json::json_pointer("/pagamentos"));
        pagamento["forma"] = "01";
        pagamento["prazo"] = 0;
        pagamento["valor"] = nota.at("totais").at("v_nota");
        nota["pagamentos"].push_back(pagamento);
        regras.Conferir(nota);
        Incluir(cadastro, "nota_fiscal", nota);
        Somar("nota_fiscal_item", 2);
        Somar("nota_fiscal_volume");
        Somar("nota_fiscal_pagamento");
    }
}

// ---- Numeros das notas sem uso

// Os rascunhos ainda nao tem numero, entao nenhum destes esta em uma nota: a emissao pula os resolvidos, e os outros
// aparecem na procura.
void ClassPovoar::NumerosSemUso(void)
{
    ClassCadastro cadastro("inutilizacao", database);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        long numero = 1;
        for (const char* situacao : { "C", "F", "P" }) {
            const long ultimo = numero + Entre(0, 2);
            Json faixa = cadastro.Novo();
            faixa["empresa"]["id"] = empresas[i];
            faixa["modelo"] = 55;
            faixa["ambiente"] = 2;
            faixa["serie"] = 1;
            faixa["primeiro"] = numero;
            faixa["ultimo"] = ultimo;
            faixa["situacao"] = situacao;
            faixa["registrado"] = DiasAtras(0, 40);
            faixa["justificativa"] = Um({ L"O gato pisou no teclado e pulou o número.", L"A nota saiu errada e ninguém quis assumir.",
                L"Emitida no caderninho do sistema antigo.", L"O estagiário testou em horário comercial." }).utf8_string();
            Incluir(cadastro, "nota_fiscal_inutilizacao", faixa);
            numero = ultimo + 1;
        }
    }
}

// ---- Manifesto

// O manifesto_nsu fica de fora: com um numero inventado, a primeira busca na Sefaz pularia notas.
void ClassPovoar::ContasCorrentes(void)
{
    ClassCadastro cadastro("conta_corrente", database);
    const Textos nomes = Embaralhar({ L"Conta do Cofrinho", "Conta que Vive no Vermelho", L"Reserva do Churrasco", "Conta do Aluguel Atrasado",
        L"Poupança do Carnaval", "Conta Secreta da Diretoria", L"Conta do Pão de Queijo" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("conta_corrente", "nome", nomes[i]).utf8_string();
        registro["tipo"] = "B";
        registro["ativo"] = true;
        registro["banco"]["id"] = Sortear("banco");
        registro["agencia"] = Digitos(4).utf8_string();
        registro["conta"] = Digitos(7).utf8_string();
        registro["conta_digito"] = Digitos(1).utf8_string();
        registro["limite"] = Valor(0, 5000);
        Json empresa = cadastro.NovoItem(Json::json_pointer("/empresas"));
        empresa["empresa"]["id"] = empresas[i];
        registro["empresas"].push_back(empresa);
        Incluir(cadastro, "conta_corrente", registro);
        Somar("conta_corrente_empresa");
    }
}

// Uma de cada jeito de contar os dias, e uma com percentuais.
void ClassPovoar::CondicoesPagamento(void)
{
    struct Nova { wxString nome; std::string contagem; std::vector<std::pair<int, int>> parcelas; }; // dias e percentual
    const std::vector<Nova> novas = { { L"Metade agora, metade quando der", "C", { { 0, 50 }, { 45, 50 } } },
        { L"Todo dia 10, sem choro", "M", { { 10, 0 }, { 10, 0 }, { 10, 0 } } }, { "Quinzena que vem eu acerto", "Q", { { 5, 0 } } },
        { "Sexta-feira, depois do expediente", "S", { { 6, 0 } } }, { "Entrada magra e o resto depois", "C", { { 0, 10 }, { 30, 30 }, { 30, 60 } } } };
    ClassCadastro cadastro("condicao_pagamento", database);
    for (const Nova& nova : novas) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("condicao_pagamento", "nome", nova.nome).utf8_string();
        registro["contagem"] = nova.contagem;
        for (const auto& [dias, percentual] : nova.parcelas) {
            Json item = cadastro.NovoItem(Json::json_pointer("/parcelas"));
            item["posicao"] = registro["parcelas"].size() + 1;
            item["dias"] = dias;
            item["percentual"] = percentual ? Json(percentual) : Json();
            registro["parcelas"].push_back(item);
        }
        ClassParcelas::Conferir(ClassParcelas::DoRegistro(registro));
        Incluir(cadastro, "condicao_pagamento", registro);
        Somar("condicao_pagamento_parcela", nova.parcelas.size());
    }
}

void ClassPovoar::CentrosCusto(void)
{
    ClassCadastro cadastro("centro_custo", database);
    const Textos nomes = Embaralhar({ "Cafezinho", L"Diretoria de Improvisos", "Setor de Puxadinhos", L"Departamento de Reuniões", "Almoxarifado Perdido",
        L"Oficina do Seu Zé" });
    for (size_t i = 0; i < QUANTIDADE; i++) {
        Json registro = cadastro.Novo();
        registro["nome"] = Livre("centro_custo", "nome", nomes[i]).utf8_string();
        Incluir(cadastro, "centro_custo", registro);
    }
}

// Umas ja venceram, outras nao. A primeira de cada tipo tem 3 parcelas, e todas tem rateio.
void ClassPovoar::ContasPagarReceber(void)
{
    ClassFinanceiro financeiro(database);
    const std::vector<std::pair<std::string, Textos>> tipos = {
        { "P", { L"Aluguel do puxadinho", L"Conserto do ventilador", L"Café para o ano inteiro", "Multa por excesso de buzina", L"Mensalidade do clube dos boletos" } },
        { "R", { "Venda no fiado", L"Aluguel do guarda-chuva", L"Conserto de bicicleta", L"Aula de samba", "Encomenda de coxinhas" } } };
    for (const auto& tipo : tipos) {
        const bool pagar = tipo.first == "P";
        ClassCadastro cadastro(pagar ? "conta_pagar" : "conta_receber", database);
        for (size_t i = 0; i < QUANTIDADE; i++) {
            const Decimal valor = Decimal::DoJson(Valor(30, 3000)) * Decimal(pagar ? -1 : 1);
            const wxString vencimento = i ? DiasAtras(-40, 20) : DiasAtras(-40, 0);
            Json registro = cadastro.Novo();
            registro["valor"] = valor.Json();
            registro["data_emissao"] = DiasAtras(21, 60);
            registro["data_vencimento"] = vencimento.utf8_string();
            registro["data_prevista"] = financeiro.ProximoDiaUtil(vencimento).utf8_string();
            registro["empresa"]["id"] = empresas[i];
            registro["pessoa"]["id"] = pessoas[i].at("id");
            registro["documento"] = Digitos(5).utf8_string();
            registro["historico"] = tipo.second[i].utf8_string();
            registro["forma_pagamento"]["id"] = Sortear("forma_pagamento");
            for (const int percentual : { 60, 40 }) {
                Json item = cadastro.NovoItem(Json::json_pointer("/rateio"));
                item["centro_custo"]["id"] = Procurar("centro_custo", percentual == 60 ? "1 = 1" : "id > 1");
                item["percentual"] = percentual;
                item["plano_contas"]["id"] = Procurar("plano_contas", wxString("codigo LIKE '") + (pagar ? percentual == 60 ? "4" : "5" : "3") +
                    ".%' AND NOT EXISTS(SELECT 1 FROM plano_contas f WHERE f.id_pai = plano_contas.id AND f.u_delete IS NULL)"); // sem outras abaixo
                registro["rateio"].push_back(item);
            }
            Json anotacao = cadastro.NovoItem(Json::json_pointer("/ocorrencias"));
            anotacao["data"] = DiasAtras(0, 5);
            anotacao["texto"] = Um({ L"Prometeu para sexta. Não disse qual.", L"O telefone toca e ninguém atende.", L"Pediu mais um prazinho." }).utf8_string();
            registro["ocorrencias"].push_back(anotacao);
            const int parcelas = i ? 1 : 3;
            wxString id;
            cadastro.Incluir(registro, [&](const Json& gravado) {
                id = cadastro.Chave(gravado);
                if (parcelas > 1) {
                    std::vector<ClassParcelas::Parcela> divididas = ClassParcelas::Dividir(pagar ? -valor : valor, vencimento, parcelas, 0);
                    for (ClassParcelas::Parcela& parcela : divididas) {
                        parcela.valor = pagar ? -parcela.valor : parcela.valor;
                    }
                    financeiro.IncluirParcelas(id, divididas);
                }
            });
            Somar("movimento_financeiro", parcelas);
            Somar("movimento_financeiro_rateio", parcelas * 2);
            Somar("movimento_financeiro_ocorrencia");
            if (i == 1 || i == 2) { // uma paga toda, com juros, e outra pela metade
                const Decimal aberto = pagar ? -valor : valor;
                ClassFinanceiro::TituloBaixa titulo = { id, aberto, i == 1 ? aberto : (aberto / Decimal(2)).Arredondar(2) };
                titulo.juros = Decimal(i == 1 ? 5 : 0);
                const wxString hoje = wxDateTime::Today().FormatISODate();
                financeiro.Baixar({ pagar, hoje, wxEmptyString, wxEmptyString, { titulo },
                    { { "1", "1", hoje, ClassFinanceiro::Total(titulo, pagar) } } }); // Dinheiro, no Caixa geral
                Somar("movimento_financeiro"); // os juros, ou a parte paga
            }
        }
    }
}

// Lancamentos avulsos, que entram e saem, e transferencias que saem do Caixa geral.
void ClassPovoar::CaixaEBancos(void)
{
    ClassFinanceiro financeiro(database);
    ClassCadastro avulsos("lancamento_avulso", database), transferencias("transferencia_conta", database);
    const Textos historicos = { L"Moeda achada no sofá", L"Tarifa por respirar no banco", L"Rendimento da poupança do porquinho", L"Café do cobrador",
        "Rifa do peru" };
    for (size_t i = 0; i < QUANTIDADE; i++) {
        const Decimal valor = Decimal::DoJson(Valor(5, 300));
        Json registro = avulsos.Novo();
        registro["data_pagto"] = DiasAtras(0, 20);
        registro["valor"] = (i % 2 ? -valor : valor).Json();
        registro["conta_corrente"]["id"] = 1; // Caixa geral
        registro["empresa"]["id"] = empresas[i];
        registro["pessoa"]["id"] = pessoas[i].at("id");
        registro["historico"] = historicos[i].utf8_string();
        registro["plano_contas"]["id"] = Procurar("plano_contas", i % 2 ? "codigo = '5.1.04.003'" : "codigo = '5.1.05.003'");
        avulsos.Incluir(registro, [&](const Json& gravado) { financeiro.AcertarLancamento(avulsos.Chave(gravado)); });
        Somar("movimento_financeiro");

        // Para uma conta que a empresa pode usar: ContasCorrentes() incluiu uma para cada.
        registro = transferencias.Novo();
        registro["data_pagto"] = DiasAtras(0, 20);
        registro["valor"] = (-Decimal::DoJson(Valor(5, 100))).Json();
        registro["conta_corrente"]["id"] = 1;
        registro["conta_destino"]["id"] = Procurar("conta_corrente", "id IN (SELECT id_conta_corrente FROM conta_corrente_empresa WHERE u_delete IS NULL AND id_empresa = " +
            TextoDoJson(empresas[i]) + ")");
        registro["empresa"]["id"] = empresas[i];
        registro["historico"] = "Levado em uma meia";
        transferencias.Incluir(registro, [&](const Json& gravado) { financeiro.AcertarLancamento(transferencias.Chave(gravado)); });
        Somar("movimento_financeiro", 2);
    }
}

// Um extrato, como o de um arquivo OFX, para a conta de cada empresa, com o que falta conciliar.
void ClassPovoar::ExtratosDoBanco(void)
{
    const Textos historicos = { L"TARIFA DO SUSPIRO", L"PIX RECEBIDO DA VOVÓ", L"COMPRA DE BALÃO", L"DÉBITO DO SOFÁ NOVO", "RENDIMENTO DE UM CENTAVO" };
    ClassCadastro regras("extrato_classificacao", database);
    const Textos textos = Embaralhar(historicos);
    for (size_t i = 0; i < QUANTIDADE; i++) {
        const wxString conta = TextoDoJson(Procurar("conta_corrente", "id IN (SELECT id_conta_corrente FROM conta_corrente_empresa WHERE u_delete IS NULL AND id_empresa = " +
            TextoDoJson(empresas[i]) + ")"));
        ExtratoOFX extrato;
        for (size_t j = 0; j < 2; j++) {
            const Decimal valor = Decimal::DoJson(Valor(1, 200));
            extrato.linhas.push_back({ DiasAtras(0, 20), j ? valor : -valor, historicos[(i + j) % historicos.size()], Digitos(6), Digitos(12) });
        }
        extrato.data_saldo = wxDateTime::Today().FormatISODate();
        extrato.saldo = Decimal::DoJson(Valor(0, 9000));
        Somar("extrato_bancario", ClassConciliacao(database).Importar(conta, extrato).novas);
        Somar("extrato_saldo");

        Json registro = regras.Novo();
        registro["texto"] = Livre("extrato_classificacao", "texto", textos[i]).utf8_string();
        registro["plano_contas"]["id"] = Procurar("plano_contas", "codigo = '5.1.04.003'");
        Incluir(regras, "extrato_classificacao", registro);
    }
}

// Algumas contas em aberto viram duas, com um acrescimo.
void ClassPovoar::Remanejamentos(void)
{
    ClassRemanejamento remanejamento(database);
    const DataSet abertas = database.Execute("SELECT id FROM movimento_financeiro WHERE u_delete IS NULL AND data_pagto IS NULL AND parcelas = 1 AND "
        "id_parcial IS NULL AND tipo IN ('P', 'R') ORDER BY id DESC" + wxString::Format(" LIMIT %d", static_cast<int>(QUANTIDADE)));
    for (const auto& conta : abertas.linhas) {
        ClassRemanejamento::Pedido pedido;
        pedido.ids = { conta[0] };
        pedido.aberto = remanejamento.Ler(pedido.ids).aberto;
        pedido.acrescimo = Decimal(5);
        pedido.historico = L"Trocada por duas depois de um cafezinho";
        pedido.parcelas = ClassParcelas::Dividir(pedido.aberto + pedido.acrescimo, wxString((wxDateTime::Today() + wxDateSpan::Days(15)).FormatISODate()), 2, 0);
        remanejamento.Remanejar(pedido);
        Somar("movimento_financeiro", 2);
        Somar("movimento_financeiro_remanejado");
    }
}

void ClassPovoar::Manifesto(void)
{
    ClassCadastro cadastro("manifesto", database);
    const Textos emitentes = Embaralhar({ L"Atacado do Primo Rico Ltda", L"Distribuidora Já Vai Chegar", L"Indústria de Parafusos Sobrando S/A",
        L"Papelaria Rasgou Pagou", L"Importadora Demora Mas Vem", L"Cafezal do Seu Zé ME" });
    // Tipo do evento de cada uma, e o que ficou escrito nele.
    const std::vector<std::pair<const char*, wxString>> eventos = { { "110110", L"Onde se lê parafuso, leia-se prego." }, { "210210", wxString() },
        { "210200", wxString() }, { "210240", L"A mercadoria voltou no mesmo caminhão." }, { "210220", wxString() } };
    for (size_t i = 0; i < QUANTIDADE; i++) {
        const auto& evento = eventos[i % eventos.size()];
        const std::string cnpj = CNPJ(), dia = DiasAtras(1, 8);
        const long numero = Entre(1, 99999);
        wxString chave = "35" + wxString(dia).Mid(2, 2) + wxString(dia).Mid(5, 2) + cnpj + "55001" + wxString::Format("%09ld", numero) + "1" + Digitos(8);
        int soma = 0;
        for (size_t j = 0; j < chave.length(); j++) { // modulo 11, da direita para a esquerda
            soma += (static_cast<int>(chave[chave.length() - 1 - j].GetValue()) - '0') * static_cast<int>(2 + j % 8);
        }
        chave += wxString::Format("%d", soma % 11 < 2 ? 0 : 11 - soma % 11);
        Json nota = cadastro.Novo();
        nota["empresa"]["id"] = empresas[i];
        nota["ambiente"] = 2;
        nota["chave"] = chave.utf8_string();
        nota["papel"] = "D";
        nota["situacao"] = "A";
        nota["manifestacao"] = i ? evento.first : "0";
        nota["tem_xml"] = false;
        nota["cpf_cnpj"] = cnpj;
        nota["nome"] = emitentes[i % emitentes.size()].utf8_string();
        nota["ie"] = "ISENTO";
        nota["tipo_nf"] = 1;
        nota["modelo"] = "55";
        nota["serie"] = 1;
        nota["numero"] = numero;
        nota["data_emissao"] = dia;
        nota["valor"] = Valor(50, 5000);
        nota["protocolo"] = ("135" + Digitos(12)).utf8_string();
        const wxString id = cadastro.Chave(Incluir(cadastro, "manifesto", nota));
        database.Execute("INSERT INTO manifesto_evento(id_manifesto, id_empresa, ambiente, chave, tipo, sequencia, ts_evento, texto, protocolo, cstat, motivo, "
            "u_insert, ts_insert) VALUES(" + id + ", " + TextoDoJson(empresas[i]) + ", 2, " + database.Escapar(chave) + ", '" + evento.first + "', 1, " +
            database.SqlAgora() + ", " + (evento.second.empty() ? wxString("NULL") : database.Escapar(evento.second)) + ", '" + "891" + Digitos(12) +
            "', 135, 'Evento registrado e vinculado a NF-e', " + wxString::Format("%lld", database.Usuario()) + ", " + database.SqlAgora() + ")");
        Somar("manifesto_evento");
    }
}
