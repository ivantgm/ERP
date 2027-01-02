#include "ClassDocumentoPedido.h"
#include "ClassControlePedido.h"
#include "ClassImagem.h"
#include "ClassMascara.h"
#include "LeitorNFe.h"
#include "Util.h"
#include <algorithm>

using Json = ClassDocumentoPedido::Json;
using Caminho = Json::json_pointer;
using Fonte = ClassDesenho::Fonte;
using Lado = ClassDesenho::Lado;
using LeitorNFe::Data;
using LeitorNFe::Mascarar;
using LeitorNFe::Mostrar;

// Medidas, em mm.
static const double MARGEM = ClassDesenho::MARGEM, UTIL = 200, FIM_DA_FOLHA = 284;
static const double CABECALHO = 32, CAIXA_DO_NUMERO = 52, TITULO = 5, LINHA = 8;
static const Fonte ROTULO = { 6 }, VALOR = { 9 }, FORTE = { 9, true }, DETALHE = { 7.5 }, GRANDE = { 15, true }, NOME = { 11, true };

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo))).Strip(wxString::both);
}

static Decimal Numero(const Json& registro, const char* campo)
{
    return Decimal::DoJson(registro.at(Caminho(campo)));
}

static void Juntar(wxString& texto, const wxString& parte, const wxString& separador = ", ")
{
    if (!parte.empty()) {
        texto += (texto.empty() ? wxString() : separador) + parte;
    }
}

namespace {
    struct Pessoa // ja com as mascaras
    {
        wxString nome, documento, ie, rua, cidade, telefone, email;
    };
    struct Coluna
    {
        const wchar_t* titulo;
        double largura;
        Lado lado = Lado::Esquerda;
    };
    class Folhas
    {
    public:
        Folhas(ClassDatabase& database, const Json& pedido) : database(database), original(pedido), pedido(ClassPedidoCompra::Vigente(pedido)),
            cancelado(Texto(pedido, "/situacao") == "C"), empresa(LerPessoa(Texto(pedido, "/empresa/id"))) {}
        std::unique_ptr<ClassDesenho> Montar(void);

    private:
        ClassDatabase& database;
        const Json& original;
        const Json pedido;
        const bool cancelado;
        const Pessoa empresa;
        wxImage logotipo;
        std::unique_ptr<ClassDesenho> desenho;
        double y = 0;

        Pessoa LerPessoa(const wxString& id) const;
        void NovaFolha(void);
        void Cabecalho(void);
        void Caber(double altura); // ou vai para outra folha
        void Titulo(const wxString& texto);
        void Campos(const std::vector<std::pair<wxString, wxString>>& campos, const std::vector<double>& larguras, Lado lado = Lado::Esquerda);
        void Paragrafo(const wxString& titulo, const wxString& texto);
        void Fornecedor(void);
        void TitulosDosItens(void);
        void Itens(void);
        void Totais(void);
        void Pagamento(void);
        void Cancelados(void);
    };
}

// O codigo, a descricao e o resto de cada item. A soma e a largura da folha.
static const std::vector<Coluna> COLUNAS = { { L"Item", 9, Lado::Centro }, { L"Código", 27 }, { L"Descrição", 77 }, { L"Un.", 10, Lado::Centro },
    { L"Quantidade", 19, Lado::Direita }, { L"Valor unitário", 20, Lado::Direita }, { L"Valor total", 20, Lado::Direita }, { L"Entrega", 18, Lado::Centro } };

Pessoa Folhas::LerPessoa(const wxString& id) const
{
    const auto ler = [&](const wxString& campos, const wxString& tabelas, const wxString& condicao) {
        const DataSet dados = database.Execute("SELECT " + campos + " FROM " + tabelas + " WHERE " + condicao + database.Escapar(id) +
            (tabelas.StartsWith("pessoa p") ? wxString() : wxString(" ORDER BY t.padrao DESC, t.id LIMIT 1")));
        return dados.linhas.empty() ? std::vector<wxString>(dados.colunas.size()) : dados.linhas[0];
    };
    const std::vector<wxString> pessoa = ler("p.nome, p.cpf_cnpj, p.ie", "pessoa p", "p.id = ");
    std::vector<wxString> endereco = ler("t.rua, t.numero, t.complemento, t.bairro, m.nome, m.uf, t.cep", "pessoa_endereco t LEFT JOIN municipio m ON m.id = t.id_municipio",
        "t.u_delete IS NULL AND t.id_pessoa = ");
    const std::vector<wxString> telefone = ler("t.numero, t.id", "pessoa_telefone t", "t.u_delete IS NULL AND t.id_pessoa = "),
        email = ler("t.email, t.id", "pessoa_email t", "t.u_delete IS NULL AND t.id_pessoa = ");
    endereco.resize(7); // sem nenhum, o MySQL pode nao dizer as colunas
    Pessoa lida;
    lida.nome = pessoa.at(0);
    lida.documento = ClassMascara(ClassMascara::Json{ { "tipo", "cpf-cnpj" } }).Mostrar(pessoa.at(1));
    lida.ie = pessoa.at(2);
    for (const size_t i : { 0, 1, 2, 3 }) {
        Juntar(lida.rua, endereco[i]);
    }
    lida.cidade = endereco[4];
    Juntar(lida.cidade, endereco[5], " - ");
    if (!endereco[6].empty()) {
        Juntar(lida.cidade, "CEP " + Mascarar(endereco[6], { "99999-999" }));
    }
    lida.telefone = telefone.empty() ? wxString() : Mascarar(telefone[0], { "9999-9999", "99999-9999", "(99) 9999-9999", "(99) 99999-9999" });
    lida.email = email.empty() ? wxString() : email[0];
    return lida;
}

// ---- Pecas

void Folhas::NovaFolha(void)
{
    desenho->NovaPagina();
    y = MARGEM;
    Cabecalho();
    if (cancelado) {
        desenho->Fundo(130, "CANCELADO", 70);
    }
}

void Folhas::Caber(double altura)
{
    if (y + altura > FIM_DA_FOLHA) {
        NovaFolha();
    }
}

void Folhas::Cabecalho(void)
{
    desenho->Quadro(MARGEM, y, UTIL - CAIXA_DO_NUMERO, CABECALHO);
    desenho->Quadro(MARGEM + UTIL - CAIXA_DO_NUMERO, y, CAIXA_DO_NUMERO, CABECALHO);
    double x = MARGEM + 2, l = UTIL - CAIXA_DO_NUMERO - 4;
    if (logotipo.IsOk()) {
        desenho->Imagem(x, y + 2, 40, CABECALHO - 4, logotipo);
        x += 43;
        l -= 43;
    }
    double alto = y + 3;
    const auto linha = [&](const wxString& texto, const Fonte& fonte) {
        if (!texto.empty()) {
            desenho->Texto(x, alto, l, texto, fonte);
            alto += fonte.Altura() + 0.4;
        }
    };
    linha(empresa.nome, NOME);
    wxString documento = empresa.documento.empty() ? wxString() : "CNPJ " + empresa.documento;
    Juntar(documento, empresa.ie.empty() ? wxString() : "IE " + empresa.ie, "   ");
    linha(documento, VALOR);
    linha(empresa.rua, VALOR);
    linha(empresa.cidade, VALOR);
    wxString contato = empresa.telefone;
    Juntar(contato, empresa.email, "   ");
    linha(contato, VALOR);

    x = MARGEM + UTIL - CAIXA_DO_NUMERO;
    desenho->Texto(x, y + 3, CAIXA_DO_NUMERO, "PEDIDO DE COMPRA", FORTE, Lado::Centro);
    desenho->Texto(x, y + 8, CAIXA_DO_NUMERO, L"Nº " + Texto(pedido, "/id"), GRANDE, Lado::Centro);
    desenho->Texto(x, y + 16, CAIXA_DO_NUMERO, "de " + Data(Texto(pedido, "/data_pedido")), VALOR, Lado::Centro);
    const wxString revisao = Texto(pedido, "/envio/revisao");
    if (cancelado) {
        desenho->Texto(x, y + 20.5, CAIXA_DO_NUMERO, "CANCELADO", FORTE, Lado::Centro);
    }
    else if (Numero(pedido, "/envio/revisao").Sinal() > 0) {
        desenho->Texto(x, y + 20.5, CAIXA_DO_NUMERO, L"Revisão " + revisao, FORTE, Lado::Centro);
    }
    y += CABECALHO + 1.5; // o numero da folha entra no fim, quando se sabe quantas sao
}

void Folhas::Titulo(const wxString& texto)
{
    desenho->Quadro(MARGEM, y, UTIL, TITULO, true);
    desenho->Texto(MARGEM + 1, y + 0.7, UTIL - 2, texto, FORTE);
    y += TITULO;
}

void Folhas::Campos(const std::vector<std::pair<wxString, wxString>>& campos, const std::vector<double>& larguras, Lado lado)
{
    double x = MARGEM;
    for (size_t i = 0; i < campos.size(); i++) {
        desenho->Quadro(x, y, larguras[i], LINHA);
        desenho->Texto(x + 1, y + 0.6, larguras[i] - 2, campos[i].first, ROTULO);
        desenho->Texto(x + 1, y + 3.6, larguras[i] - 2, campos[i].second, i + 1 == campos.size() && lado == Lado::Direita ? FORTE : VALOR, lado);
        x += larguras[i];
    }
    y += LINHA;
}

void Folhas::Paragrafo(const wxString& titulo, const wxString& texto)
{
    if (texto.empty()) {
        return;
    }
    Caber(TITULO + 3 * VALOR.Altura());
    Titulo(titulo);
    y += 0.8;
    for (const wxString& linha : desenho->Quebrar(texto, UTIL - 2, VALOR)) {
        Caber(VALOR.Altura());
        desenho->Texto(MARGEM + 1, y, UTIL - 2, linha, VALOR);
        y += VALOR.Altura();
    }
    y += 2;
}

// ---- O pedido

void Folhas::Fornecedor(void)
{
    const Pessoa fornecedor = LerPessoa(Texto(pedido, "/fornecedor/id"));
    Titulo("Fornecedor");
    Campos({ { "Nome", fornecedor.nome }, { "CNPJ ou CPF", fornecedor.documento }, { L"Inscrição estadual", fornecedor.ie } }, { 125, 42, 33 });
    Campos({ { L"Endereço", fornecedor.rua }, { L"Município", fornecedor.cidade } }, { 115, 85 });
    Campos({ { "Telefone", fornecedor.telefone }, { "E-mail", fornecedor.email }, { "Pedido no fornecedor", Texto(pedido, "/envio/numero_fornecedor") } }, { 42, 103, 55 });
    y += 1.5;

    static const std::vector<std::pair<wxString, wxString>> FRETES = { { "0", "Por conta do fornecedor (CIF)" }, { "1", "Por conta da empresa (FOB)" }, { "2", "Por conta de terceiros" },
        { "3", L"Próprio, do fornecedor" }, { "4", L"Próprio, da empresa" }, { "9", "Sem frete" } };
    const auto frete = std::find_if(FRETES.begin(), FRETES.end(), [&](const auto& um) { return um.first == Texto(pedido, "/mod_frete"); });
    const DataSet comprador = database.Execute("SELECT nome FROM usuario WHERE id = " + database.Escapar(Texto(pedido, "/id_comprador")));
    Titulo("Entrega");
    Campos({ { L"Previsão", Data(Texto(pedido, "/data_entrega")) }, { "Local", Texto(pedido, "/local/nome") }, { "Comprador", comprador.linhas.empty() ? wxString() :
        comprador.linhas[0][0] } }, { 30, 100, 70 });
    Campos({ { "Frete", frete == FRETES.end() ? wxString() : frete->second }, { "Transportadora", Texto(pedido, "/transportadora/nome") } }, { 65, 135 });
    y += 1.5;
}

void Folhas::TitulosDosItens(void)
{
    double x = MARGEM;
    desenho->Quadro(MARGEM, y, UTIL, TITULO, true);
    for (const Coluna& coluna : COLUNAS) {
        desenho->Texto(x + 0.7, y + 0.9, coluna.largura - 1.4, coluna.titulo, { 7.5, true }, coluna.lado);
        x += coluna.largura;
    }
    y += TITULO;
}

void Folhas::Itens(void)
{
    std::vector<Json> itens(pedido.at("itens").begin(), pedido.at("itens").end());
    std::stable_sort(itens.begin(), itens.end(), [](const Json& um, const Json& outro) { return Numero(um, "/posicao") < Numero(outro, "/posicao"); });
    TitulosDosItens();
    for (const Json& item : itens) {
        const double da_descricao = COLUNAS[2].largura - 1.4;
        const std::vector<wxString> descricao = desenho->Quebrar(Texto(item, "/descricao"), da_descricao, VALOR);
        wxString detalhe, entregas;
        const wxString codigo = Texto(item, "/codigo_fornecedor"), sku = Texto(item, "/produto/sku");
        if (!sku.empty() && sku != codigo) {
            detalhe = L"Nosso código: " + sku;
        }
        static const std::pair<const char*, const wchar_t*> VALORES[] = { { "/desconto", L"Desconto" }, { "/v_ipi", L"IPI" }, { "/v_st", L"ICMS ST" }, { "/frete", L"Frete" },
            { "/seguro", L"Seguro" }, { "/outras", L"Outras despesas" } };
        wxString valores;
        for (const auto& valor : VALORES) {
            if (Numero(item, valor.first).Sinal() != 0) {
                Juntar(valores, valor.second + (" " + Mostrar(Numero(item, valor.first))), "; ");
            }
        }
        std::vector<Json> partes(item.at("entregas").begin(), item.at("entregas").end());
        std::stable_sort(partes.begin(), partes.end(), [](const Json& uma, const Json& outra) { return Texto(uma, "/data") < Texto(outra, "/data"); });
        for (const Json& parte : partes) {
            Juntar(entregas, Mostrar(Numero(parte, "/quantidade"), 0, 4) + " em " + Data(Texto(parte, "/data")), "; ");
        }
        std::vector<wxString> detalhes;
        for (const wxString& texto : { detalhe, valores, entregas.empty() ? wxString() : "Entregas: " + entregas, Texto(item, "/observacao") }) {
            if (!texto.empty()) {
                const std::vector<wxString> linhas = desenho->Quebrar(texto, da_descricao, DETALHE);
                detalhes.insert(detalhes.end(), linhas.begin(), linhas.end());
            }
        }
        const std::vector<wxString> codigos = desenho->Quebrar(codigo, COLUNAS[1].largura - 1.4, VALOR);
        const double altura = std::max(descricao.size() * VALOR.Altura() + detalhes.size() * DETALHE.Altura(), codigos.size() * VALOR.Altura()) + 1.6;
        if (y + altura > FIM_DA_FOLHA) {
            NovaFolha();
            TitulosDosItens();
        }
        const wxString entrega = Texto(item, "/data_entrega").empty() ? Texto(pedido, "/data_entrega") : Texto(item, "/data_entrega");
        const wxString unicos[] = { Texto(item, "/posicao"), "", "", Texto(item, "/unidade"), Mostrar(Numero(item, "/quantidade"), 0, 4), Mostrar(Numero(item, "/valor_unitario"), 2, 6),
            Mostrar(Numero(item, "/valor_total")), partes.size() > 1 ? wxString("Em partes") : Data(entrega) };
        double x = MARGEM;
        for (size_t i = 0; i < COLUNAS.size(); i++) {
            desenho->Quadro(x, y, COLUNAS[i].largura, altura);
            desenho->Texto(x + 0.7, y + 0.8, COLUNAS[i].largura - 1.4, unicos[i], VALOR, COLUNAS[i].lado);
            double alto = y + 0.8;
            for (const wxString& linha : i == 1 ? codigos : i == 2 ? descricao : std::vector<wxString>()) {
                desenho->Texto(x + 0.7, alto, COLUNAS[i].largura - 1.4, linha, VALOR);
                alto += VALOR.Altura();
            }
            for (const wxString& linha : i == 2 ? detalhes : std::vector<wxString>()) {
                desenho->Texto(x + 0.7, alto, COLUNAS[i].largura - 1.4, linha, DETALHE);
                alto += DETALHE.Altura();
            }
            x += COLUNAS[i].largura;
        }
        y += altura;
    }
    y += 1.5;
}

void Folhas::Totais(void)
{
    Caber(TITULO + LINHA + 1.5);
    Titulo("Valores, em R$");
    const Json& valores = pedido.at("valores");
    std::vector<std::pair<wxString, wxString>> campos;
    for (const auto& campo : { std::make_pair("/v_produtos", L"Produtos"), std::make_pair("/v_desconto", L"Desconto"), std::make_pair("/v_frete", L"Frete"),
            std::make_pair("/v_seguro", L"Seguro"), std::make_pair("/v_outras", L"Outras despesas"), std::make_pair("/v_ipi", L"IPI"), std::make_pair("/v_st", L"ICMS ST"),
            std::make_pair("/v_total", L"Total do pedido") }) {
        campos.push_back({ campo.second, Mostrar(Numero(valores, campo.first)) });
    }
    Campos(campos, std::vector<double>(campos.size(), UTIL / campos.size()), Lado::Direita);
    y += 1.5;
}

void Folhas::Pagamento(void)
{
    const wxString condicao = Texto(pedido, "/financeiro/condicao_pagamento/nome"), forma = Texto(pedido, "/financeiro/forma_pagamento/nome");
    wxString texto = condicao.empty() ? wxString() : L"Condição: " + condicao;
    Juntar(texto, forma.empty() ? wxString() : "Forma: " + forma, "; ");
    if (!condicao.empty() && !cancelado) {
        Json com_parcelas = pedido;
        ClassPedidoCompra(database).Completar(com_parcelas);
        wxString parcelas;
        for (const Json& parcela : com_parcelas.at("financeiro").at("previstas")) {
            Juntar(parcelas, Data(Texto(parcela, "/data_vencimento")) + " R$ " + Mostrar(Numero(parcela, "/valor")), "; ");
        }
        Juntar(texto, parcelas.empty() ? wxString() : L"Parcelas previstas, pela entrega: " + parcelas, "\n");
    }
    Paragrafo("Pagamento", texto);
}

void Folhas::Cancelados(void)
{
    if (cancelado) {
        return;
    }
    wxString texto;
    for (const Json& item : original.at("itens")) {
        const Decimal cancelada = Numero(item, "/quantidade_cancelada");
        if (cancelada.Sinal() > 0) {
            Juntar(texto, "Item " + Texto(item, "/posicao") + " - " + Texto(item, "/descricao") + ": " + Mostrar(cancelada, 0, 4) + " " + Texto(item, "/unidade"), "\n");
        }
    }
    Paragrafo(L"Cancelados: não entregar", texto);
}

std::unique_ptr<ClassDesenho> Folhas::Montar(void)
{
    const DataSet imagem = database.Execute("SELECT HEX(logotipo) FROM empresa WHERE logotipo IS NOT NULL AND id_pessoa = " + database.Escapar(Texto(pedido, "/empresa/id")));
    if (!imagem.linhas.empty() && !imagem.linhas[0][0].empty()) {
        logotipo = ClassImagem::DoHex(imagem.linhas[0][0]);
    }
    desenho = std::make_unique<ClassDesenho>("Pedido de compra " + Texto(pedido, "/id"));
    NovaFolha();
    Fornecedor();
    Itens();
    Totais();
    Pagamento();
    Cancelados();
    Paragrafo(L"Observação", Texto(pedido, "/obs_fornecedor"));
    for (int i = 0; i < desenho->Paginas(); i++) {
        desenho->IrPara(i);
        desenho->Texto(MARGEM + UTIL - CAIXA_DO_NUMERO, MARGEM + 26, CAIXA_DO_NUMERO, wxString::Format("Folha %d de %d", i + 1, desenho->Paginas()), DETALHE, Lado::Centro);
        desenho->Texto(MARGEM, FIM_DA_FOLHA + 3, UTIL, wxString::Format(L"Na nota fiscal, informe em cada item o número deste pedido, %s (campo xPed), e o número do item (campo nItemPed).",
            Texto(pedido, "/id")), DETALHE, Lado::Centro);
    }
    return std::move(desenho);
}

// ---- O documento

ClassDocumentoPedido::ClassDocumentoPedido(ClassDatabase& database, const wxString& id)
    : database(database), pedido(ClassCadastro("pedido_compra", database).Ler(id))
{
}

wxString ClassDocumentoPedido::Arquivo(void) const
{
    const wxString revisao = Texto(pedido, "/envio/revisao");
    return "pedido-de-compra-" + Texto(pedido, "/id") + (Numero(pedido, "/envio/revisao").Sinal() > 0 ? "-revisao-" + revisao : wxString()) + ".pdf";
}

std::unique_ptr<ClassDesenho> ClassDocumentoPedido::Desenhar(void) const
{
    return Folhas(database, pedido).Montar();
}

ClassEmail::Mensagem ClassDocumentoPedido::Email(void) const
{
    ClassControlePedido(database).ConferirEnvio(pedido);
    const wxString id = Texto(pedido, "/id"), empresa = Texto(pedido, "/empresa/nome"), revisao = Texto(pedido, "/envio/revisao"), dia = Data(Texto(pedido, "/data_pedido"));
    const bool cancelado = Texto(pedido, "/situacao") == "C", revisado = Numero(pedido, "/envio/revisao").Sinal() > 0;
    ClassEmail::Mensagem mensagem;
    const DataSet email = database.Execute("SELECT email FROM pessoa_email WHERE u_delete IS NULL AND id_pessoa = " + database.Escapar(Texto(pedido, "/fornecedor/id")) +
        " ORDER BY padrao DESC, id LIMIT 1");
    mensagem.para = email.linhas.empty() ? wxString() : email.linhas[0][0];
    mensagem.assunto = (cancelado ? wxString("Cancelamento do pedido") : wxString("Pedido")) + " de compra " + id + (revisado && !cancelado ? L", revisão " + revisao : wxString()) +
        ", de " + empresa;
    if (cancelado) {
        mensagem.texto = wxString::Format(L"Olá,\n\nO pedido de compra %s, de %s, foi cancelado. Por favor, não entregue a mercadoria, e responda para confirmar.", id, dia);
    }
    else {
        mensagem.texto = revisado ? wxString::Format(L"Olá,\n\nSegue a revisão %s do pedido de compra %s, de %s. Ela vale no lugar do que foi enviado antes.", revisao, id, dia) :
            wxString::Format(L"Olá,\n\nSegue o pedido de compra %s, de %s.", id, dia);
        mensagem.texto += L"\n\nTotal: R$ " + Mostrar(Numero(ClassPedidoCompra::Vigente(pedido), "/valores/v_total"));
        const wxString entrega = Texto(pedido, "/data_entrega");
        if (!entrega.empty()) {
            mensagem.texto += L"\nEntrega prevista: " + Data(entrega);
        }
        mensagem.texto += L"\n\nPor favor, responda para confirmar o pedido e o dia da entrega. Na nota fiscal, informe o número do pedido (xPed) e o do item (nItemPed).";
    }
    const DataSet final = database.Execute("SELECT email_final FROM empresa WHERE id_pessoa = " + database.Escapar(Texto(pedido, "/empresa/id")));
    mensagem.texto += "\n\n" + (final.linhas.empty() || final.linhas[0][0].empty() ? empresa : final.linhas[0][0]);
    mensagem.anexos = { { Arquivo(), Desenhar()->PDF() } };
    return mensagem;
}

void ClassDocumentoPedido::Enviar(const ClassEmail::Mensagem& mensagem, const ClassEmail::Executor& executor) const
{
    if (mensagem.anexos.empty()) {
        throw ERPException(L"Deixe marcado o PDF do pedido: sem ele, o fornecedor não recebe os itens.");
    }
    ClassEmail::Enviar(ClassEmail::DaEmpresa(database, Texto(pedido, "/empresa/id")), mensagem, executor);
    try {
        ClassControlePedido(database).RegistrarEnvio(pedido, "E-mail para " + mensagem.para + "\nAssunto: " + mensagem.assunto, mensagem.anexos[0].nome, mensagem.anexos[0].conteudo);
    }
    catch (const ERPException& e) {
        throw ERPException(L"O e-mail foi enviado, mas o pedido não mudou de situação. Não precisa enviar de novo: feche esta janela e use Mais > Marcar como enviado.\n\n" +
            e.Mensagem());
    }
}

void ClassDocumentoPedido::MarcarEnviado(void) const
{
    ClassControlePedido controle(database);
    controle.ConferirEnvio(pedido);
    controle.RegistrarEnvio(pedido, L"Marcado à mão", Arquivo(), Desenhar()->PDF());
}
