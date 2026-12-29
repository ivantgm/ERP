#include "ClassDanfeNFCe.h"
#include "ClassException.h"
#include "LeitorNFe.h"
#include <algorithm>

using Fonte = ClassDesenho::Fonte;
using Lado = ClassDesenho::Lado;
using namespace LeitorNFe;

static const double LADO_QRCODE = 25; // em mm: o menor que o manual aceita
static const double LOGOTIPO_L = 20, LOGOTIPO_A = 16;

static const std::pair<const char*, const wchar_t*> PAGAMENTOS[] = { { "01", L"Dinheiro" }, { "02", L"Cheque" }, { "03", L"Cartão de crédito" },
    { "04", L"Cartão de débito" }, { "05", L"Cartão da loja" }, { "10", L"Vale alimentação" }, { "11", L"Vale refeição" }, { "12", L"Vale presente" },
    { "13", L"Vale combustível" }, { "14", L"Duplicata mercantil" }, { "15", L"Boleto" }, { "16", L"Depósito bancário" }, { "17", L"PIX" },
    { "18", L"Transferência ou carteira digital" }, { "19", L"Fidelidade ou cashback" }, { "20", L"PIX" }, { "21", L"Crédito em loja" },
    { "22", L"Pagamento eletrônico" }, { "90", L"Sem pagamento" } };

static wxString Pagamento(const Grupo& pagamento)
{
    const wxString forma = pagamento.Texto("tPag");
    for (const auto& um : PAGAMENTOS) {
        if (forma == um.first) {
            return um.second;
        }
    }
    return pagamento.Texto("xPag").empty() ? wxString("Outros") : pagamento.Texto("xPag");
}

// Nao quebra no meio.
static wxString Inteiro(wxString texto)
{
    texto.Replace(" ", L"\u00A0");
    return texto;
}

namespace {
    class DanfeNFCe : private Nota
    {
    public:
        DanfeNFCe(const std::string& texto, const wxImage& logotipo, bool cancelada, int bobina)
            : Nota(texto), logotipo(logotipo), cancelada(cancelada), pendente(ide.Texto("tpEmis") == "9" && protocolo.Texto("nProt").empty()),
            estreita(bobina < 70), corpo{ estreita ? 7.0 : 8.0 }, forte{ corpo.pontos, true }, miudo{ corpo.pontos - 1 },
            desenho(std::make_unique<ClassDesenho>("DANFE NFC-e " + chave, bobina)), esquerda(desenho->Margem()), util(desenho->Largura() - 2 * esquerda) {}
        std::unique_ptr<ClassDesenho> Montar(void);

    private:
        const wxImage& logotipo;
        const bool cancelada, pendente, estreita;
        const Fonte corpo, forte, miudo;
        std::unique_ptr<ClassDesenho> desenho;
        const double esquerda, util;
        double y = 0;

        void Via(const wxString& nome);
        // Os textos descem o "y", e quebram onde precisar.
        void Texto(const wxString& texto, const Fonte& fonte, Lado lado = Lado::Centro);
        void Texto(double x, double l, const wxString& texto, const Fonte& fonte, Lado lado);
        void Dupla(const wxString& nome, const wxString& valor, const Fonte& fonte); // nas duas pontas da linha
        void Separar(void);
        void Destaque(const std::vector<wxString>& linhas);

        void Cabecalho(void);
        void Itens(void);
        void Totais(void);
        void Consulta(const wxString& via);
        std::vector<std::pair<wxString, Fonte>> Consumidor(void) const;
        std::vector<std::pair<wxString, Fonte>> Identificacao(const wxString& via) const;
        void Mensagens(void);
    };
}

// ---- Pecas

void DanfeNFCe::Texto(double x, double l, const wxString& texto, const Fonte& fonte, Lado lado)
{
    for (const wxString& linha : desenho->Quebrar(texto, l, fonte)) {
        desenho->Texto(x, y, l, linha, fonte, lado);
        y += fonte.Altura();
    }
}

void DanfeNFCe::Texto(const wxString& texto, const Fonte& fonte, Lado lado)
{
    Texto(esquerda, util, texto, fonte, lado);
}

void DanfeNFCe::Dupla(const wxString& nome, const wxString& valor, const Fonte& fonte)
{
    const double do_valor = desenho->LarguraDoTexto(valor, fonte) + 1;
    desenho->Texto(esquerda + util - do_valor, y, do_valor, valor, fonte, Lado::Direita);
    Texto(esquerda, util - do_valor - 1, nome, fonte, Lado::Esquerda);
}

void DanfeNFCe::Separar(void)
{
    y += 1;
    desenho->Linha(esquerda, y, esquerda + util, y, true);
    y += 1;
}

void DanfeNFCe::Destaque(const std::vector<wxString>& linhas)
{
    const Fonte grande = { corpo.pontos + 2, true };
    const double alto = y + 1;
    y = alto + 1;
    for (const wxString& linha : linhas) {
        Texto(linha, grande);
    }
    y += 1;
    desenho->Quadro(esquerda, alto, util, y - alto);
    y += 1;
}

// ---- Partes, na ordem do manual

void DanfeNFCe::Cabecalho(void)
{
    double x = esquerda, l = util;
    const double alto = y;
    const bool ao_lado = logotipo.IsOk() && !estreita;
    if (logotipo.IsOk()) {
        desenho->Imagem(ao_lado ? x : x + (l - LOGOTIPO_L) / 2, y, LOGOTIPO_L, LOGOTIPO_A, logotipo);
        if (ao_lado) {
            x += LOGOTIPO_L + 2;
            l -= LOGOTIPO_L + 2;
        }
        else {
            y += LOGOTIPO_A + 1;
        }
    }
    const Grupo endereco = emit.Abrir("enderEmit");
    const Lado lado = ao_lado ? Lado::Esquerda : Lado::Centro;
    Texto(x, l, emit.Texto("xNome"), forte, lado);
    Texto(x, l, Inteiro("CNPJ: " + DocumentoDe(emit)) + "  " + Inteiro("IE: " + emit.Texto("IE")), corpo, lado);
    Texto(x, l, Rua(endereco) + ", " + endereco.Texto("xBairro") + ", " + endereco.Texto("xMun") + " - " + endereco.Texto("UF"), corpo, lado);
    y = ao_lado ? std::max(y, alto + LOGOTIPO_A) + 1 : y + 1;
    Texto(L"Documento Auxiliar da Nota Fiscal de Consumidor Eletrônica", forte);
}

void DanfeNFCe::Itens(void)
{
    // Embaixo da descricao, que usa a linha inteira.
    const double colunas[] = { 0.24, 0.12, 0.3, 0.34 };
    const auto linha = [&](const std::vector<wxString>& valores, const Fonte& fonte) {
        double x = esquerda;
        for (size_t i = 0; i < valores.size(); i++) {
            const double l = colunas[i] * util;
            desenho->Texto(x + (i == 1 ? 1 : 0), y, l - (i == 1 ? 1 : 0), valores[i], fonte, i == 1 ? Lado::Esquerda : Lado::Direita);
            x += l;
        }
        y += fonte.Altura();
    };
    Texto(L"Código  Descrição", forte, Lado::Esquerda);
    linha({ "Qtde.", "Un", "Valor unit.", "Valor total" }, forte);
    y += 0.5;
    for (const Grupo& det : dets) {
        const Grupo prod = det.Abrir("prod");
        const Decimal valor = Valores(det).produto, quantidade = prod.Numero("qCom");
        Texto(prod.Texto("cProd") + "  " + prod.Texto("xProd"), corpo, Lado::Esquerda);
        if (!det.Texto("infAdProd").empty()) {
            Texto(det.Texto("infAdProd"), miudo, Lado::Esquerda);
        }
        linha({ Mostrar(quantidade, 0, 4), prod.Texto("uCom"), por_fora && quantidade > 0 ? Mostrar(valor / quantidade, 2, 4) :
            Mostrar(prod.Numero("vUnCom"), 2, 4), Mostrar(valor) }, corpo);
    }
}

void DanfeNFCe::Totais(void)
{
    const Comercial soma = Soma();
    const Decimal total = Total(), acrescimos = total - soma.produto + soma.desconto; // o frete, as despesas e o que mais somar
    Dupla("Qtde. total de itens", wxString::Format("%zu", dets.size()), corpo);
    Dupla("Valor total R$", Mostrar(soma.produto), corpo);
    if (soma.desconto.Sinal()) {
        Dupla("Desconto R$", Mostrar(soma.desconto), corpo);
    }
    if (acrescimos.Sinal()) {
        Dupla(L"Acréscimos R$", Mostrar(acrescimos), corpo);
    }
    if (soma.desconto.Sinal() || acrescimos.Sinal()) {
        Dupla("Valor a pagar R$", Mostrar(total), { corpo.pontos + 2, true });
    }
    y += 0.5;
    Dupla("Forma de pagamento", "Valor pago R$", forte);
    for (const Grupo& pagamento : nota.Abrir("pag").Filhos("detPag")) {
        Dupla(Pagamento(pagamento), Mostrar(pagamento.Numero("vPag")), corpo);
    }
    if (nota.Numero("pag/vTroco").Sinal()) {
        Dupla("Troco R$", Mostrar(nota.Numero("pag/vTroco")), corpo);
    }
}

std::vector<std::pair<wxString, Fonte>> DanfeNFCe::Consumidor(void) const
{
    const wxString documento = DocumentoDe(dest);
    if (documento.empty()) {
        return { { L"CONSUMIDOR NÃO IDENTIFICADO", forte } };
    }
    std::vector<std::pair<wxString, Fonte>> linhas = { { wxString("CONSUMIDOR ") + (dest.Tem("CNPJ") ? "CNPJ: " : dest.Tem("CPF") ? "CPF: " : "Id. Estrangeiro: ") +
        documento, forte } };
    if (!dest.Texto("xNome").empty()) {
        linhas.push_back({ dest.Texto("xNome"), corpo });
    }
    const Grupo endereco = dest.Abrir("enderDest");
    if (endereco.Existe()) {
        linhas.push_back({ Rua(endereco) + ", " + endereco.Texto("xBairro") + ", " + endereco.Texto("xMun") + " - " + endereco.Texto("UF"), corpo });
    }
    return linhas;
}

std::vector<std::pair<wxString, Fonte>> DanfeNFCe::Identificacao(const wxString& via) const
{
    const wxString emissao = ide.Texto("dhEmi"), quando = protocolo.Texto("dhRecbto");
    std::vector<std::pair<wxString, Fonte>> linhas = { { Inteiro(L"NFC-e nº " + NumeroDaNota(ide)) + "  " + Inteiro(L"Série " + Serie(ide)), forte },
        { Data(emissao) + " " + Hora(emissao) + (via.empty() ? wxString() : "  " + Inteiro(via)), forte } };
    if (!protocolo.Texto("nProt").empty()) {
        linhas.push_back({ L"Protocolo de autorização: " + protocolo.Texto("nProt"), corpo });
        linhas.push_back({ L"Data de autorização: " + Data(quando) + " " + Hora(quando), corpo });
    }
    return linhas;
}

void DanfeNFCe::Consulta(const wxString& via)
{
    Texto("Consulte pela Chave de Acesso em", forte);
    wxString endereco = suplemento.Texto("urlChave");
    if (desenho->LarguraDoTexto(endereco, corpo) > util) { // quebra depois de uma barra ou de um ponto, e nao no meio de uma palavra
        size_t corte = endereco.length();
        while (corte > 0 && (!wxString("/.").Contains(endereco[corte - 1]) || desenho->LarguraDoTexto(endereco.Left(corte), corpo) > util)) {
            corte--;
        }
        if (corte > 0) {
            Texto(endereco.Left(corte), corpo);
            endereco = endereco.Mid(corte);
        }
    }
    Texto(endereco, corpo);
    const wxString grupos = ChaveEmGrupos(chave);
    Texto(grupos, desenho->LarguraDoTexto(grupos, miudo) <= util ? miudo : corpo); // em uma linha, se der
    y += 1;

    std::vector<std::pair<wxString, Fonte>> textos = Consumidor();
    const std::vector<std::pair<wxString, Fonte>> da_nota = Identificacao(via);
    textos.insert(textos.end(), da_nota.begin(), da_nota.end());
    const wxString qrcode = suplemento.Texto("qrCode");
    if (qrcode.empty()) {
        throw ERPException(L"O XML da NFC-e está sem o QR Code.");
    }
    const double lado = ClassDesenho::LadoDoQRCode(LADO_QRCODE, qrcode), branco = 3; // em volta dele
    const double ao_lado = util - lado - 2 * branco;
    y += branco - 1;
    if (ao_lado > 32) { // cabem os dois na mesma altura
        double alto = 0;
        for (const auto& texto : textos) {
            alto += desenho->Quebrar(texto.first, ao_lado, texto.second).size() * texto.second.Altura();
        }
        const double comeco = y, bloco = std::max(lado, alto);
        desenho->QRCode(esquerda + branco, comeco + (bloco - lado) / 2, LADO_QRCODE, qrcode);
        y = comeco + (bloco - alto) / 2;
        for (const auto& texto : textos) {
            Texto(esquerda + lado + 2 * branco, ao_lado, texto.first, texto.second, Lado::Esquerda);
        }
        y = comeco + bloco + branco - 1;
        return;
    }
    desenho->QRCode(esquerda + (util - lado) / 2, y, LADO_QRCODE, qrcode);
    y += lado + branco;
    for (const auto& texto : textos) {
        Texto(texto.first, texto.second);
    }
}

void DanfeNFCe::Mensagens(void)
{
    const Grupo adicionais = nota.Abrir("infAdic");
    if (ide.Texto("tpAmb") == "2") {
        Texto(L"EMITIDA EM AMBIENTE DE HOMOLOGAÇÃO – SEM VALOR FISCAL", forte);
    }
    if (!adicionais.Texto("infAdFisco").empty()) {
        Texto(adicionais.Texto("infAdFisco"), corpo);
    }
    if (!adicionais.Texto("infCpl").empty()) {
        y += 1;
        Texto(adicionais.Texto("infCpl"), corpo);
    }
    if (por_fora) {
        y += 1;
        Texto(L"Os preços já incluem o IBS, a CBS e o Imposto Seletivo.", miudo);
    }
}

void DanfeNFCe::Via(const wxString& nome)
{
    static const std::vector<wxString> CONTINGENCIA = { L"EMITIDA EM CONTINGÊNCIA", L"Pendente de autorização" };
    desenho->NovaPagina();
    y = 3;
    Cabecalho();
    if (cancelada) {
        Destaque({ "NFC-e CANCELADA" });
    }
    if (pendente) {
        Destaque(CONTINGENCIA);
    }
    Separar();
    Itens();
    Separar();
    Totais();
    Separar();
    Consulta(nome);
    if (pendente) {
        Destaque(CONTINGENCIA);
    }
    Separar();
    Mensagens();
    y += 3;
}

std::unique_ptr<ClassDesenho> DanfeNFCe::Montar(void)
{
    if (!pendente && !cancelada && protocolo.Texto("nProt").empty()) {
        throw ERPException(L"Esta NFC-e ainda não foi autorizada pela Sefaz.");
    }
    if (pendente) {
        Via("Via do Consumidor");
        Via("Via do Estabelecimento");
    }
    else {
        Via(wxString());
    }
    desenho->Cortar(y);
    return std::move(desenho);
}

std::unique_ptr<ClassDesenho> ClassDanfeNFCe::Desenhar(const std::string& xml, const wxImage& logotipo, bool cancelada, int bobina)
{
    return DanfeNFCe(xml, logotipo, cancelada, bobina).Montar();
}
