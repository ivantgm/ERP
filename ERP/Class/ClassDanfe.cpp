#include "ClassDanfe.h"
#include "ClassException.h"
#include "ClassMascara.h"
#include "Decimal.h"
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/xml/xml.h>
#include <algorithm>
#include <vector>

using Fonte = ClassDesenho::Fonte;
using Lado = ClassDesenho::Lado;

// Medidas, em mm. As letras sao as do modelo novo: menores que as do antigo, porque ha mais campos.
static const double MARGEM = ClassDesenho::MARGEM, UTIL = 200, FIM_DA_FOLHA = 292;
static const double LINHA = 7, TITULO = 4.2, IDENTIFICACAO = 32, CANHOTO = 17, CABECALHO_ITENS = 6;
static const double ADICIONAIS_MINIMO = 28, ADICIONAIS_MAXIMO = 70;
static const Fonte ROTULO = { 5.5 }, VALOR = { 8 }, FORTE = { 8, true }, DO_TITULO = { 7, true };
static const Fonte DESCRICAO = { 7 }, DETALHE = { 6 }, TRIBUTO = { 5.5 };

// ---- Leitura do XML

namespace {
    // Um grupo do XML. O que nao existe tambem e um, vazio, para ler sem perguntar antes.
    class Grupo
    {
    public:
        explicit Grupo(const wxXmlNode* no = nullptr) : no(no) {}
        bool Existe(void) const { return no != nullptr; }
        wxString Nome(void) const { return no ? no->GetName() : wxString(); }
        std::vector<Grupo> Filhos(const wxString& nome = wxString()) const
        {
            std::vector<Grupo> filhos;
            for (const wxXmlNode* filho = no ? no->GetChildren() : nullptr; filho; filho = filho->GetNext()) {
                if (filho->GetType() == wxXML_ELEMENT_NODE && (nome.empty() || filho->GetName() == nome)) {
                    filhos.push_back(Grupo(filho));
                }
            }
            return filhos;
        }
        Grupo Abrir(const wxString& caminho) const // o primeiro; "*" e qualquer nome
        {
            const wxString nome = caminho.BeforeFirst('/'), resto = caminho.AfterFirst('/');
            for (const Grupo& filho : Filhos(nome == "*" ? wxString() : nome)) {
                const Grupo achado = resto.empty() ? filho : filho.Abrir(resto);
                if (achado.Existe()) {
                    return achado;
                }
            }
            return Grupo();
        }
        bool Tem(const wxString& caminho) const { return Abrir(caminho).Existe(); }
        wxString Texto(const wxString& caminho) const
        {
            const Grupo campo = Abrir(caminho);
            return campo.no ? campo.no->GetNodeContent().Strip(wxString::both) : wxString();
        }
        Decimal Numero(const wxString& caminho) const
        {
            Decimal numero;
            return Decimal::Ler(Texto(caminho), numero) ? numero : Decimal();
        }
        wxString Atributo(const wxString& nome) const { return no ? no->GetAttribute(nome) : wxString(); }

    private:
        const wxXmlNode* no;
    };

    class Documento
    {
    public:
        explicit Documento(const std::string& texto)
        {
            const wxLogNull sem_log;
            wxMemoryInputStream entrada(texto.data(), texto.size());
            if (texto.empty() || !xml.Load(entrada)) {
                throw ERPException(L"O XML da nota não pôde ser lido.");
            }
        }
        // O elemento com este nome, na raiz ou dentro dela.
        Grupo Achar(const wxString& nome) const
        {
            const Grupo raiz(xml.GetRoot());
            return raiz.Nome() == nome ? raiz : raiz.Abrir(nome);
        }

    private:
        wxXmlDocument xml;
    };
}

// ---- Como cada valor aparece

// "1234.5" vira "1.234,50". As casas alem das minimas so aparecem se nao forem zero.
static wxString Mostrar(const Decimal& valor, int casas = 2, int maximo = 0)
{
    wxString texto = valor.Arredondar(std::max(casas, maximo)).Texto(casas);
    const bool negativo = texto.StartsWith("-", &texto);
    wxString inteiro = texto.BeforeFirst('.');
    const wxString fracao = texto.AfterFirst('.');
    for (int i = static_cast<int>(inteiro.length()) - 3; i > 0; i -= 3) {
        inteiro.insert(i, ".");
    }
    return (negativo ? "-" : "") + inteiro + (fracao.empty() ? wxString() : "," + fracao);
}

static wxString SeTiver(const Decimal& valor, int casas = 2)
{
    return valor.Sinal() ? Mostrar(valor, casas) : wxString();
}

static wxString Percentual(const Decimal& valor)
{
    return Mostrar(valor, 2, 4) + "%";
}

static wxString Data(const wxString& iso) // so o dia, de uma data com ou sem a hora
{
    return iso.length() < 10 ? wxString() : iso.Mid(8, 2) + "/" + iso.Mid(5, 2) + "/" + iso.Left(4);
}

static wxString Hora(const wxString& iso)
{
    return iso.Mid(11, 8);
}

static wxString Mascarar(const wxString& texto, std::initializer_list<const char*> mascaras)
{
    ClassMascara::Json no = { { "tipo", "texto" }, { "mascaras", ClassMascara::Json::array() } };
    for (const char* mascara : mascaras) {
        no["mascaras"].push_back(mascara);
    }
    return ClassMascara(no).Mostrar(texto);
}

static wxString DocumentoDe(const Grupo& pessoa)
{
    static const ClassMascara mascara(ClassMascara::Json{ { "tipo", "cpf-cnpj" } });
    for (const char* campo : { "CNPJ", "CPF" }) {
        if (!pessoa.Texto(campo).empty()) {
            return mascara.Mostrar(pessoa.Texto(campo));
        }
    }
    return pessoa.Texto("idEstrangeiro");
}

static wxString Fone(const wxString& fone)
{
    return Mascarar(fone, { "9999-9999", "99999-9999", "(99) 9999-9999", "(99) 99999-9999" });
}

static wxString CEP(const wxString& cep)
{
    return Mascarar(cep, { "99999-999" });
}

static wxString NumeroDaNota(const Grupo& ide)
{
    const wxString numero = ide.Texto("nNF").Pad(9 - std::min<size_t>(9, ide.Texto("nNF").length()), '0', false);
    return numero.Left(3) + "." + numero.Mid(3, 3) + "." + numero.Mid(6);
}

static wxString Serie(const Grupo& ide)
{
    return ide.Texto("serie").Pad(3 - std::min<size_t>(3, ide.Texto("serie").length()), '0', false);
}

static wxString ChaveEmGrupos(const wxString& chave)
{
    wxString texto;
    for (size_t i = 0; i < chave.length(); i += 4) {
        texto += (i ? " " : "") + chave.Mid(i, 4);
    }
    return texto;
}

static wxString Rua(const Grupo& endereco)
{
    const wxString complemento = endereco.Texto("xCpl");
    return endereco.Texto("xLgr") + ", " + endereco.Texto("nro") + (complemento.empty() ? wxString() : " - " + complemento);
}

static wxString Opcao(const wxString& valor, const std::vector<std::pair<const char*, const wchar_t*>>& opcoes)
{
    for (const auto& opcao : opcoes) {
        if (valor == opcao.first) {
            return valor + " - " + opcao.second;
        }
    }
    return valor;
}

// ---- Pecas do desenho

namespace {
    struct Campo
    {
        double largura; // parte da linha; o ultimo fica com o que sobrar
        const wchar_t* rotulo;
        wxString valor;
        Lado lado = Lado::Esquerda;
        bool forte = false;
    };
}

static void Preencher(ClassDesenho& desenho, double x, double y, double l, double a, const wxString& rotulo, const wxString& valor,
    Lado lado = Lado::Esquerda, bool forte = false)
{
    desenho.Quadro(x, y, l, a);
    desenho.Texto(x + 0.7, y + 0.4, l - 1.4, rotulo, ROTULO);
    desenho.Texto(x + 0.7, y + a - 3.7, l - 1.4, valor, forte ? FORTE : VALOR, lado);
}

static double LinhaDeCampos(ClassDesenho& desenho, double y, const std::vector<Campo>& campos) // devolve onde ela acaba
{
    double x = MARGEM;
    for (const Campo& campo : campos) {
        const double l = &campo == &campos.back() ? MARGEM + UTIL - x : campo.largura * UTIL;
        Preencher(desenho, x, y, l, LINHA, campo.rotulo, campo.valor, campo.lado, campo.forte);
        x += l;
    }
    return y + LINHA;
}

static double Titulo(ClassDesenho& desenho, double y, const wxString& texto)
{
    desenho.Quadro(MARGEM, y + 1, UTIL, TITULO, true);
    desenho.Texto(MARGEM + 0.7, y + 1.7, UTIL - 1.4, texto, DO_TITULO);
    return y + 1 + TITULO;
}

static double Linhas(ClassDesenho& desenho, double x, double y, double l, const std::vector<wxString>& linhas, const Fonte& fonte, Lado lado = Lado::Esquerda)
{
    for (const wxString& linha : linhas) {
        desenho.Texto(x, y, l, linha, fonte, lado);
        y += fonte.Altura();
    }
    return y;
}

// ---- Itens

namespace {
    struct Tributo // vazio, a posicao dele fica em branco
    {
        wxString rotulo;
        wxString valor;
    };
    struct Item
    {
        std::vector<wxString> descricao, detalhes;
        wxString classificacao, cst, cfop;
        std::vector<wxString> quantidades, unidades, unitarios;
        wxString total;
        Tributo bases[4], aliquotas[6], valores[6]; // as duas ultimas, em pares: a linha e a posicao dividida por 2
        double altura = 0;
    };
    // Os valores com o IBS, a CBS e o Seletivo dentro.
    struct Comercial
    {
        Decimal produto, desconto, frete, seguro, outras;
        Comercial& operator+=(const Comercial& outro)
        {
            produto += outro.produto;
            desconto += outro.desconto;
            frete += outro.frete;
            seguro += outro.seguro;
            outras += outro.outras;
            return *this;
        }
    };

    class Danfe
    {
    public:
        Danfe(const std::string& texto, const wxImage& logotipo, bool cancelada);
        std::unique_ptr<ClassDesenho> Montar(void);

    private:
        const Documento xml;
        const Grupo nota, ide, emit, dest, total, protocolo;
        const wxImage& logotipo;
        const bool cancelada;
        const wxString chave;
        std::vector<Grupo> dets;
        int folha = 1; // que esta sendo desenhada
        bool por_fora = false; // o IBS, a CBS e o Seletivo foram somados ao preco do XML
        std::unique_ptr<ClassDesenho> desenho;

        static Decimal TributosPorFora(const Grupo& det);
        Comercial Valores(const Grupo& det) const;
        Item LerItem(const Grupo& det) const;
        static void LerReforma(const Grupo& imposto, Item& item);

        double Canhoto(double y);
        double Cabecalho(double y);
        void Emitente(double y, double l);
        double Pessoa(double y);
        double Local(double y, const char* grupo, const wchar_t* titulo);
        double Fatura(double y);
        double Totais(double y);
        double Servicos(double y);
        double Transporte(double y);
        wxString Informacoes(void) const;
        void AbrirItens(double y, double fim);
        void DesenharItem(const Item& item, double y);
        void Pares(const Tributo* pares, double x, double y, double l);
        void Fundo(void);
    };
}

static const double COLUNAS[] = { 0.205, 0.062, 0.072, 0.08, 0.08, 0.135, 0.156, 0.21 }; // partes da largura
static const wchar_t* const TITULOS[] = { L"DESCRIÇÃO DO PRODUTO / SERVIÇO", L"CST / CFOP", L"QTD / UN", L"VLR UNIT", L"VLR TOTAL",
    L"BASES DE CÁLCULO", L"ALÍQUOTAS", L"VALOR DOS TRIBUTOS" };

static double Coluna(int qual) // onde ela comeca
{
    double x = MARGEM;
    for (int i = 0; i < qual; i++) {
        x += COLUNAS[i] * UTIL;
    }
    return x;
}

Danfe::Danfe(const std::string& texto, const wxImage& logotipo, bool cancelada)
    : xml(texto), nota(xml.Achar("infNFe").Existe() ? xml.Achar("infNFe") : xml.Achar("NFe").Abrir("infNFe")), ide(nota.Abrir("ide")), emit(nota.Abrir("emit")),
    dest(nota.Abrir("dest")), total(nota.Abrir("total")), protocolo(xml.Achar("protNFe").Abrir("infProt")), logotipo(logotipo), cancelada(cancelada),
    chave(nota.Atributo("Id").Mid(3)), dets(nota.Filhos("det"))
{
    if (chave.length() != 44 || dets.empty()) {
        throw ERPException(L"O XML não é o de uma NF-e.");
    }
    // O XML nao diz se eles foram somados. O total com eles (vNFTot) so existe quando sao cobrados, e a diferenca para
    // o outro total precisa ser a soma deles.
    const Decimal diferenca = total.Numero("vNFTot") - total.Numero("ICMSTot/vNF");
    if (diferenca > 0) {
        Decimal soma;
        for (const Grupo& det : dets) {
            soma += det.Texto("prod/indTot") == "0" ? Decimal() : TributosPorFora(det);
        }
        const double sobra = (diferenca - soma).Double();
        por_fora = sobra < 0.1 && sobra > -0.1;
    }
}

// O que a nota soma ao total: no regime comum, no monofasico e o Seletivo.
Decimal Danfe::TributosPorFora(const Grupo& det)
{
    const Grupo reforma = det.Abrir("imposto/IBSCBS");
    return reforma.Numero("gIBSCBS/vIBS") + reforma.Numero("gIBSCBS/gCBS/vCBS") + reforma.Numero("gIBSCBSMono/vTotIBSMonoItem") +
        reforma.Numero("gIBSCBSMono/vTotCBSMonoItem") + det.Numero("imposto/IS/vIS");
}

// Os tributos incidem tambem sobre o frete e as outras despesas, e o desconto os diminui: cada um leva a sua parte. O
// que sobrar dos arredondamentos fica no produto, para a soma dar o que foi cobrado.
Comercial Danfe::Valores(const Grupo& det) const
{
    const Grupo prod = det.Abrir("prod");
    Comercial valores = { prod.Numero("vProd"), prod.Numero("vDesc"), prod.Numero("vFrete"), prod.Numero("vSeg"), prod.Numero("vOutro") };
    const Decimal liquido = valores.produto - valores.desconto + valores.frete + valores.seguro + valores.outras;
    const Decimal tributos = por_fora ? TributosPorFora(det) : Decimal();
    if (!tributos.Sinal()) {
        return valores;
    }
    if (liquido > 0) {
        for (Decimal* valor : { &valores.desconto, &valores.frete, &valores.seguro, &valores.outras }) {
            *valor = (*valor + *valor * tributos / liquido).Arredondar(2);
        }
    }
    valores.produto = liquido + tributos + valores.desconto - valores.frete - valores.seguro - valores.outras;
    return valores;
}

// A aliquota efetiva, se ha reducao ou e uma compra do governo; senao, a normal.
static Decimal Aliquota(const Grupo& grupo, const char* campo)
{
    return grupo.Tem("gRed/pAliqEfet") ? grupo.Numero("gRed/pAliqEfet") : grupo.Numero(campo);
}

void Danfe::LerReforma(const Grupo& imposto, Item& item)
{
    const Grupo comum = imposto.Abrir("IBSCBS/gIBSCBS"), mono = imposto.Abrir("IBSCBS/gIBSCBSMono"), seletivo = imposto.Abrir("IS");
    if (comum.Existe()) {
        const Grupo uf = comum.Abrir("gIBSUF"), mun = comum.Abrir("gIBSMun"), cbs = comum.Abrir("gCBS");
        item.bases[1] = { "IBS/CBS", Mostrar(comum.Numero("vBC")) };
        item.aliquotas[1] = { "CBS", Percentual(Aliquota(cbs, "pCBS")) };
        item.valores[1] = { "CBS", Mostrar(cbs.Numero("vCBS")) };
        item.aliquotas[2] = { "IBS UF", Percentual(Aliquota(uf, "pIBSUF")) };
        item.valores[2] = { "IBS UF", Mostrar(uf.Numero("vIBSUF")) };
        item.aliquotas[4] = { "IBS MUN", Percentual(Aliquota(mun, "pIBSMun")) };
        item.valores[4] = { "IBS MUN", Mostrar(mun.Numero("vIBSMun")) };
    }
    else if (mono.Existe()) { // por unidade: a base e a quantidade, e a aliquota, em reais
        item.bases[1] = { "IBS/CBS", Mostrar(mono.Numero("*/qBCMono"), 2, 4) };
        item.aliquotas[1] = { "CBS", Mostrar(mono.Numero("*/adRemCBS"), 2, 4) };
        item.valores[1] = { "CBS", Mostrar(mono.Numero("vTotCBSMonoItem")) };
        item.aliquotas[2] = { "IBS", Mostrar(mono.Numero("*/adRemIBS"), 2, 4) };
        item.valores[2] = { "IBS", Mostrar(mono.Numero("vTotIBSMonoItem")) };
    }
    if (seletivo.Existe()) {
        const bool por_unidade = seletivo.Tem("adRemIS") && !seletivo.Numero("pIS").Sinal();
        item.bases[2] = { "IS", por_unidade ? Mostrar(seletivo.Numero("qTrib"), 2, 4) : Mostrar(seletivo.Numero("vBCIS")) };
        item.aliquotas[5] = { "IS", por_unidade ? Mostrar(seletivo.Numero("adRemIS"), 2, 4) : Percentual(seletivo.Numero("pIS")) };
        item.valores[5] = { "IS", Mostrar(seletivo.Numero("vIS")) };
    }
}

Item Danfe::LerItem(const Grupo& det) const
{
    const Grupo prod = det.Abrir("prod"), imposto = det.Abrir("imposto"), icms = imposto.Abrir("ICMS/*"), ipi = imposto.Abrir("IPI/IPITrib");
    const double largura = COLUNAS[0] * UTIL - 1.4;
    Item item;
    item.descricao = desenho->Quebrar(prod.Texto("cProd") + " - " + prod.Texto("xProd"), largura, DESCRICAO);

    wxString detalhes = det.Texto("infAdProd");
    const auto mais = [&](const wxString& texto) { detalhes += (detalhes.empty() ? "" : "\n") + texto; };
    for (const Grupo& lote : prod.Filhos("rastro")) {
        mais(wxString::Format(L"Lote %s, %s, fab. %s, val. %s", lote.Texto("nLote"), Mostrar(lote.Numero("qLote"), 0, 3), Data(lote.Texto("dFab")),
            Data(lote.Texto("dVal"))));
    }
    for (const Grupo& origem : det.Filhos("DFeReferenciado")) {
        const wxString numero = origem.Texto("nItem");
        mais("Nota de origem: " + ChaveEmGrupos(origem.Texto("chaveAcesso")) + (numero.empty() ? wxString() : ", item " + numero));
    }
    if (!prod.Texto("nFCI").empty()) {
        mais("FCI " + prod.Texto("nFCI"));
    }
    if (icms.Numero("vICMSST").Sinal()) {
        mais(L"ICMS ST: base " + Mostrar(icms.Numero("vBCST")) + ", valor " + Mostrar(icms.Numero("vICMSST")));
    }
    if (imposto.Tem("IS/adRemIS")) {
        mais("IS por unidade: " + Mostrar(imposto.Numero("IS/qTrib"), 2, 4) + " " + imposto.Texto("IS/uTrib") + " x " + Mostrar(imposto.Numero("IS/adRemIS"), 2, 4));
    }
    item.detalhes = desenho->Quebrar(detalhes, largura, DETALHE);
    const wxString classe = imposto.Texto("IBSCBS/cClassTrib");
    item.classificacao = "[NCM " + prod.Texto("NCM") + "]" + (classe.empty() ? wxString() : " [cClassTrib " + classe + "]");

    item.cst = icms.Texto("orig") + icms.Texto("CST") + icms.Texto("CSOSN");
    item.cfop = prod.Texto("CFOP");
    const Decimal valor = Valores(det).produto, quantidade = prod.Numero("qCom"), tributavel = prod.Numero("qTrib");
    const auto unitario = [&](const char* campo, const Decimal& quantos) {
        return por_fora && quantos > 0 ? Mostrar(valor / quantos, 2, 4) : Mostrar(prod.Numero(campo), 2, 10);
    };
    item.quantidades.push_back(Mostrar(quantidade, 0, 4));
    item.unidades.push_back("[" + prod.Texto("uCom") + "]");
    item.unitarios.push_back(unitario("vUnCom", quantidade));
    if (prod.Texto("uTrib") != prod.Texto("uCom") || tributavel != quantidade) {
        item.quantidades.push_back(Mostrar(tributavel, 0, 4));
        item.unidades.push_back("[" + prod.Texto("uTrib") + "]");
        item.unitarios.push_back(unitario("vUnTrib", tributavel));
    }
    item.total = Mostrar(valor);

    if (icms.Tem("vBC") || icms.Tem("vICMS")) {
        item.bases[0] = { "ICMS", Mostrar(icms.Numero("vBC")) };
        item.aliquotas[0] = { "ICMS", Percentual(icms.Numero("pICMS")) };
        item.valores[0] = { "ICMS", Mostrar(icms.Numero("vICMS")) };
    }
    if (ipi.Existe()) {
        const bool por_unidade = ipi.Tem("vUnid");
        item.bases[3] = { "IPI", por_unidade ? Mostrar(ipi.Numero("qUnid"), 2, 4) : Mostrar(ipi.Numero("vBC")) };
        item.aliquotas[3] = { "IPI", por_unidade ? Mostrar(ipi.Numero("vUnid"), 2, 4) : Percentual(ipi.Numero("pIPI")) };
        item.valores[3] = { "IPI", Mostrar(ipi.Numero("vIPI")) };
    }
    LerReforma(imposto, item);

    const double da_descricao = item.descricao.size() * DESCRICAO.Altura() + (item.detalhes.size() + 1) * DETALHE.Altura();
    const double da_quantidade = (item.quantidades.size() + item.unidades.size()) * DETALHE.Altura();
    item.altura = std::max({ da_descricao, da_quantidade, 4 * TRIBUTO.Altura() }) + 1.2;
    return item;
}

// Liga o nome ao valor com pontos, para o olho nao se perder.
static void Pontilhado(ClassDesenho& desenho, const Tributo& tributo, double x, double y, double l, const Fonte& fonte)
{
    if (tributo.rotulo.empty()) {
        return;
    }
    const double nome = desenho.LarguraDoTexto(tributo.rotulo, fonte), valor = desenho.LarguraDoTexto(tributo.valor, fonte);
    const double ponto = desenho.LarguraDoTexto(".", fonte), livre = l - nome - valor;
    desenho.Texto(x, y, l, tributo.rotulo, fonte);
    if (livre > 2 * ponto) {
        desenho.Texto(x + nome, y, livre, wxString('.', static_cast<size_t>(livre / ponto)), fonte, Lado::Direita);
    }
    desenho.Texto(x + nome, y, l - nome, tributo.valor, fonte, Lado::Direita);
}

void Danfe::Pares(const Tributo* pares, double x, double y, double l)
{
    static const double MEIO = 1.6; // para a barra entre os dois
    const double cada = (l - MEIO) / 2;
    for (int i = 0; i < 6; i += 2) {
        const double linha = y + i / 2 * TRIBUTO.Altura();
        Pontilhado(*desenho, pares[i], x, linha, cada, TRIBUTO);
        Pontilhado(*desenho, pares[i + 1], x + cada + MEIO, linha, cada, TRIBUTO);
        if (!pares[i].rotulo.empty() && !pares[i + 1].rotulo.empty()) {
            desenho->Texto(x + cada, linha, MEIO, "/", TRIBUTO, Lado::Centro);
        }
    }
}

void Danfe::DesenharItem(const Item& item, double y)
{
    const auto x = [](int coluna) { return Coluna(coluna) + 0.7; };
    const auto l = [](int coluna) { return COLUNAS[coluna] * UTIL - 1.4; };
    const double alto = y + 0.5;
    const double depois = Linhas(*desenho, x(0), Linhas(*desenho, x(0), alto, l(0), item.descricao, DESCRICAO), l(0), item.detalhes, DETALHE);
    desenho->Texto(x(0), depois, l(0), item.classificacao, DETALHE, Lado::Direita);
    Pontilhado(*desenho, { "CST", item.cst }, x(1), alto, l(1), DETALHE);
    Pontilhado(*desenho, { "CFOP", item.cfop }, x(1), alto + DETALHE.Altura(), l(1), DETALHE);
    double da_quantidade = alto;
    for (size_t i = 0; i < item.quantidades.size(); i++) {
        desenho->Texto(x(2), da_quantidade, l(2), item.quantidades[i], DETALHE, Lado::Centro);
        desenho->Texto(x(2), da_quantidade + DETALHE.Altura(), l(2), item.unidades[i], DETALHE, Lado::Centro);
        desenho->Texto(x(3), da_quantidade, l(3), item.unitarios[i], DETALHE, Lado::Direita);
        da_quantidade += 2 * DETALHE.Altura();
    }
    desenho->Texto(x(4), alto, l(4), item.total, DETALHE, Lado::Direita);
    double da_base = alto;
    for (const Tributo& base : item.bases) {
        Pontilhado(*desenho, base, x(5), da_base, l(5), TRIBUTO);
        da_base += TRIBUTO.Altura();
    }
    Pares(item.aliquotas, x(6), alto, l(6));
    Pares(item.valores, x(7), alto, l(7));
}

// O quadro e o titulo das colunas, ate o fim do espaco dos itens nesta folha.
void Danfe::AbrirItens(double y, double fim)
{
    const double titulos = Titulo(*desenho, y, L"DADOS DOS PRODUTOS / SERVIÇOS");
    desenho->Quadro(MARGEM, titulos, UTIL, fim - titulos);
    desenho->Linha(MARGEM, titulos + CABECALHO_ITENS, MARGEM + UTIL, titulos + CABECALHO_ITENS);
    const Fonte fonte = { 6, true };
    for (int i = 0; i < 8; i++) {
        const double l = COLUNAS[i] * UTIL;
        const std::vector<wxString> linhas = desenho->Quebrar(TITULOS[i], l - 1, fonte);
        Linhas(*desenho, Coluna(i) + 0.5, titulos + (CABECALHO_ITENS - linhas.size() * fonte.Altura()) / 2, l - 1, linhas, fonte, Lado::Centro);
        if (i) {
            desenho->Linha(Coluna(i), titulos, Coluna(i), fim);
        }
    }
}

// ---- Quadros

double Danfe::Canhoto(double y)
{
    const double da_nota = 32, texto = UTIL - da_nota, data = texto * 0.25;
    desenho->Quadro(MARGEM, y, texto, 9);
    Linhas(*desenho, MARGEM + 1, y + 0.6, texto - 2, desenho->Quebrar("RECEBEMOS DE " + emit.Texto("xNome") +
        L" OS PRODUTOS E/OU SERVIÇOS CONSTANTES DA NOTA FISCAL ELETRÔNICA INDICADA AO LADO", texto - 2, DETALHE), DETALHE);
    desenho->Texto(MARGEM + 1, y + 6, texto - 2, L"EMISSÃO: " + Data(ide.Texto("dhEmi")) + "   DEST./REM.: " + dest.Texto("xNome") + "   VALOR TOTAL: R$ " +
        Mostrar(total.Tem("vNFTot") ? total.Numero("vNFTot") : total.Numero("ICMSTot/vNF")), DETALHE);
    Preencher(*desenho, MARGEM, y + 9, data, CANHOTO - 9, "DATA DE RECEBIMENTO", wxString());
    Preencher(*desenho, MARGEM + data, y + 9, texto - data, CANHOTO - 9, L"IDENTIFICAÇÃO E ASSINATURA DO RECEBEDOR", wxString());
    desenho->Quadro(MARGEM + texto, y, da_nota, CANHOTO);
    desenho->Texto(MARGEM + texto, y + 1.5, da_nota, "NF-e", { 12, true }, Lado::Centro);
    desenho->Texto(MARGEM + texto, y + 7.8, da_nota, L"Nº " + NumeroDaNota(ide), FORTE, Lado::Centro);
    desenho->Texto(MARGEM + texto, y + 11.8, da_nota, L"SÉRIE " + Serie(ide), FORTE, Lado::Centro);
    desenho->Linha(MARGEM, y + CANHOTO + 1.5, MARGEM + UTIL, y + CANHOTO + 1.5, true);
    return y + CANHOTO + 3;
}

void Danfe::Emitente(double y, double l)
{
    double x = MARGEM + 1, alto = y + 1, largura = l - 2, altura = IDENTIFICACAO - 2;
    desenho->Quadro(MARGEM, y, l, IDENTIFICACAO);
    if (logotipo.IsOk()) {
        if (logotipo.GetWidth() > logotipo.GetHeight() * 2) { // comprido: em cima do nome
            desenho->Imagem(x, alto, largura, 12, logotipo);
            alto += 12.5;
            altura -= 12.5;
        }
        else {
            const double do_logo = largura * 0.36;
            desenho->Imagem(x, alto, do_logo, altura, logotipo);
            x += do_logo + 1;
            largura -= do_logo + 1;
        }
    }
    const Grupo endereco = emit.Abrir("enderEmit");
    std::vector<wxString> linhas = desenho->Quebrar(Rua(endereco) + "\n" + endereco.Texto("xBairro") + " - " + endereco.Texto("xMun") + "/" + endereco.Texto("UF") +
        "\nCEP " + CEP(endereco.Texto("CEP")) + (endereco.Texto("fone").empty() ? wxString() : "  Fone " + Fone(endereco.Texto("fone"))), largura, DESCRICAO);
    Fonte do_nome = { 11, true };
    std::vector<wxString> nome;
    for (;; do_nome.pontos -= 0.5) {
        nome = desenho->Quebrar(emit.Texto("xNome"), largura, do_nome);
        if (nome.size() * do_nome.Altura() + linhas.size() * DESCRICAO.Altura() <= altura || do_nome.pontos <= 7) {
            break;
        }
    }
    const double ocupa = nome.size() * do_nome.Altura() + 0.5 + linhas.size() * DESCRICAO.Altura();
    const double depois = Linhas(*desenho, x, alto + std::max(0.0, (altura - ocupa) / 2), largura, nome, do_nome, Lado::Centro);
    Linhas(*desenho, x, depois + 0.5, largura, linhas, DESCRICAO, Lado::Centro);
}

double Danfe::Cabecalho(double y)
{
    const double do_emitente = 76, do_danfe = 34, x = MARGEM + do_emitente, da_chave = MARGEM + do_emitente + do_danfe, l = UTIL - do_emitente - do_danfe;
    Emitente(y, do_emitente);

    desenho->Quadro(x, y, do_danfe, IDENTIFICACAO);
    desenho->Texto(x, y + 1, do_danfe, "DANFE", { 12, true }, Lado::Centro);
    desenho->Texto(x, y + 6.2, do_danfe, "DOCUMENTO AUXILIAR DA", DETALHE, Lado::Centro);
    desenho->Texto(x, y + 8.6, do_danfe, L"NOTA FISCAL ELETRÔNICA", DETALHE, Lado::Centro);
    desenho->Texto(x + 3, y + 13, 20, "0 - ENTRADA", DESCRICAO);
    desenho->Texto(x + 3, y + 16, 20, L"1 - SAÍDA", DESCRICAO);
    desenho->Quadro(x + 24, y + 12.8, 6, 6);
    desenho->Texto(x + 24, y + 13.7, 6, ide.Texto("tpNF"), { 11, true }, Lado::Centro);
    desenho->Texto(x, y + 20.2, do_danfe, L"Nº " + NumeroDaNota(ide), { 9, true }, Lado::Centro);
    desenho->Texto(x, y + 24, do_danfe, L"SÉRIE " + Serie(ide), FORTE, Lado::Centro);
    desenho->Texto(x, y + 27.6, do_danfe, wxString::Format("FOLHA %d/%d", folha, desenho->Paginas()), VALOR, Lado::Centro);

    desenho->Quadro(da_chave, y, l, IDENTIFICACAO);
    desenho->CodigoDeBarras(da_chave + 4, y + 1.5, l - 8, 11.5, chave);
    desenho->Linha(da_chave, y + 14.5, da_chave + l, y + 14.5);
    desenho->Texto(da_chave + 0.7, y + 14.9, l - 1.4, "CHAVE DE ACESSO", ROTULO);
    desenho->Texto(da_chave + 1, y + 17.6, l - 2, ChaveEmGrupos(chave), { 9, true }, Lado::Centro);
    desenho->Linha(da_chave, y + 22.5, da_chave + l, y + 22.5);
    desenho->Texto(da_chave + 1, y + 24.2, l - 2, "Consulta de autenticidade no portal nacional da NF-e,", DESCRICAO, Lado::Centro);
    desenho->Texto(da_chave + 1, y + 27.2, l - 2, "www.nfe.fazenda.gov.br/portal, ou no site da Sefaz autorizadora", DESCRICAO, Lado::Centro);

    const wxString numero = protocolo.Texto("nProt");
    y = LinhaDeCampos(*desenho, y + IDENTIFICACAO, { { 0.55, L"NATUREZA DA OPERAÇÃO", ide.Texto("natOp") },
        { 0, L"PROTOCOLO DE AUTORIZAÇÃO DE USO", numero.empty() ? wxString(L"NF-e sem autorização de uso da Sefaz") :
            numero + " - " + Data(protocolo.Texto("dhRecbto")) + " " + Hora(protocolo.Texto("dhRecbto")), Lado::Direita } });
    y = LinhaDeCampos(*desenho, y, { { 0.36, L"INSCRIÇÃO ESTADUAL", emit.Texto("IE") },
        { 0.31, L"INSCRIÇÃO ESTADUAL DO SUBSTITUTO TRIBUTÁRIO", emit.Texto("IEST") }, { 0, L"CNPJ / CPF", DocumentoDe(emit) } });
    // O segundo fica em branco: a NT ainda nao deixa preencher.
    return LinhaDeCampos(*desenho, y, { { 0.5, L"CÓDIGO DO REGIME TRIBUTÁRIO", Opcao(emit.Texto("CRT"), { { "1", L"SIMPLES NACIONAL" },
        { "2", L"SIMPLES NACIONAL - EXCESSO DE SUBLIMITE DE RECEITA BRUTA" }, { "3", L"REGIME NORMAL" }, { "4", L"SIMPLES NACIONAL - MEI" } }) },
        { 0, L"TIPO DE REGIME DE APURAÇÃO DO IBS E DA CBS", wxString() } });
}

double Danfe::Pessoa(double y)
{
    const Grupo endereco = dest.Abrir("enderDest");
    const bool exterior = endereco.Texto("UF") == "EX";
    const wxString saida = ide.Texto("dhSaiEnt");
    y = Titulo(*desenho, y, L"DESTINATÁRIO / REMETENTE");
    y = LinhaDeCampos(*desenho, y, { { 0.57, L"NOME / RAZÃO SOCIAL", dest.Texto("xNome") }, { 0.26, L"CNPJ / CPF", DocumentoDe(dest) },
        { 0, L"DATA DE EMISSÃO", Data(ide.Texto("dhEmi")), Lado::Centro } });
    y = LinhaDeCampos(*desenho, y, { { 0.46, L"ENDEREÇO", endereco.Existe() ? Rua(endereco) : wxString() }, { 0.24, L"BAIRRO / DISTRITO", endereco.Texto("xBairro") },
        { 0.13, L"CEP", CEP(endereco.Texto("CEP")) }, { 0, L"DATA DE ENTRADA / SAÍDA", Data(saida), Lado::Centro } });
    return LinhaDeCampos(*desenho, y, { { 0.34, L"MUNICÍPIO", endereco.Texto("xMun") + (exterior ? " - " + endereco.Texto("xPais") : wxString()) },
        { 0.17, L"FONE / FAX", Fone(endereco.Texto("fone")) }, { 0.06, L"UF", endereco.Texto("UF"), Lado::Centro },
        { 0.26, L"INSCRIÇÃO ESTADUAL", dest.Texto("IE") }, { 0, L"HORA DE SAÍDA", Hora(saida), Lado::Centro } });
}

double Danfe::Local(double y, const char* grupo, const wchar_t* titulo)
{
    const Grupo local = nota.Abrir(grupo);
    if (!local.Existe()) {
        return y;
    }
    y = Titulo(*desenho, y, titulo);
    y = LinhaDeCampos(*desenho, y, { { 0.57, L"NOME / RAZÃO SOCIAL", local.Texto("xNome") }, { 0.26, L"CNPJ / CPF", DocumentoDe(local) },
        { 0, L"INSCRIÇÃO ESTADUAL", local.Texto("IE") } });
    return LinhaDeCampos(*desenho, y, { { 0.36, L"ENDEREÇO", Rua(local) }, { 0.18, L"BAIRRO / DISTRITO", local.Texto("xBairro") },
        { 0.1, L"CEP", CEP(local.Texto("CEP")) }, { 0.18, L"MUNICÍPIO", local.Texto("xMun") }, { 0.04, L"UF", local.Texto("UF"), Lado::Centro },
        { 0, L"FONE / FAX", Fone(local.Texto("fone")) } });
}

double Danfe::Fatura(double y)
{
    static const size_t POR_LINHA = 4, MAXIMO = 40;
    const std::vector<Grupo> parcelas = nota.Abrir("cobr").Filhos("dup");
    if (parcelas.empty()) {
        return y;
    }
    y = Titulo(*desenho, y, "FATURA / DUPLICATAS");
    const double l = UTIL / POR_LINHA;
    const size_t quantas = std::min(parcelas.size(), MAXIMO);
    for (size_t i = 0; i < quantas; i++) {
        const Grupo& parcela = parcelas[i];
        const double x = MARGEM + i % POR_LINHA * l, alto = y + i / POR_LINHA * LINHA;
        Preencher(*desenho, x, alto, l * 0.28, LINHA, L"NÚMERO", parcela.Texto("nDup"));
        Preencher(*desenho, x + l * 0.28, alto, l * 0.35, LINHA, "VENCIMENTO", Data(parcela.Texto("dVenc")), Lado::Centro);
        const bool ultima = i + 1 == MAXIMO && parcelas.size() > MAXIMO;
        Preencher(*desenho, x + l * 0.63, alto, l * 0.37, LINHA, "VALOR", ultima ? wxString("e outras, no XML") : Mostrar(parcela.Numero("vDup")), Lado::Direita);
    }
    return y + (quantas + POR_LINHA - 1) / POR_LINHA * LINHA;
}

double Danfe::Totais(double y)
{
    const Lado direita = Lado::Direita;
    const Grupo icms = total.Abrir("ICMSTot"), reforma = total.Abrir("IBSCBSTot"), mono = reforma.Abrir("gMono");
    Comercial soma = { icms.Numero("vProd"), icms.Numero("vDesc"), icms.Numero("vFrete"), icms.Numero("vSeg"), icms.Numero("vOutro") };
    if (por_fora) {
        soma = Comercial();
        for (const Grupo& det : dets) {
            if (det.Texto("prod/indTot") != "0") {
                soma += Valores(det);
            }
        }
    }
    y = Titulo(*desenho, y, "TOTAL DOS PRODUTOS E TOTAL DA NOTA");
    y = LinhaDeCampos(*desenho, y, { { 0.18, L"VALOR TOTAL DOS PRODUTOS", Mostrar(soma.produto), direita }, { 0.15, L"VALOR DO FRETE", Mostrar(soma.frete), direita },
        { 0.15, L"VALOR DO SEGURO", Mostrar(soma.seguro), direita }, { 0.15, L"DESCONTO", Mostrar(soma.desconto), direita },
        { 0.17, L"OUTRAS DESPESAS", Mostrar(soma.outras), direita },
        { 0, L"VALOR TOTAL DA NOTA", Mostrar(total.Tem("vNFTot") ? total.Numero("vNFTot") : icms.Numero("vNF")), direita, true } });

    y = Titulo(*desenho, y, "TOTAL DO ICMS / IPI");
    y = LinhaDeCampos(*desenho, y, { { 0.2, L"BASE DE CÁLCULO DO ICMS", Mostrar(icms.Numero("vBC")), direita },
        { 0.2, L"VALOR DO ICMS", Mostrar(icms.Numero("vICMS")), direita },
        { 0.2, L"BASE DE CÁLCULO DO ICMS ST", Mostrar(icms.Numero("vBCST")), direita }, { 0.2, L"VALOR DO ICMS ST", Mostrar(icms.Numero("vST")), direita },
        { 0, L"VALOR DO IPI", Mostrar(icms.Numero("vIPI")), direita } });
    const auto algum = [](const Grupo& grupo, std::initializer_list<const char*> campos) {
        return std::any_of(campos.begin(), campos.end(), [&](const char* campo) { return grupo.Numero(campo).Sinal() != 0; });
    };
    if (algum(icms, { "vFCP", "vFCPST", "vICMSUFDest", "vFCPUFDest" })) {
        y = LinhaDeCampos(*desenho, y, { { 0.25, L"VALOR DO FCP", SeTiver(icms.Numero("vFCP")), direita },
            { 0.25, L"VALOR DO FCP RETIDO POR ST", SeTiver(icms.Numero("vFCPST")), direita },
            { 0.25, L"VALOR DO DIFAL NA UF DE DESTINO", SeTiver(icms.Numero("vICMSUFDest")), direita },
            { 0, L"VALOR DO FCP NA UF DE DESTINO", SeTiver(icms.Numero("vFCPUFDest")), direita } });
    }
    if (algum(icms, { "qBCMono", "vICMSMono", "qBCMonoReten", "vICMSMonoReten" })) {
        y = LinhaDeCampos(*desenho, y, { { 0.25, L"BC DO ICMS MONOFÁSICO", Mostrar(icms.Numero("qBCMono")), direita },
            { 0.25, L"VALOR DO ICMS MONOFÁSICO", Mostrar(icms.Numero("vICMSMono")), direita },
            { 0.25, L"BC DO ICMS MONOFÁSICO POR RETENÇÃO", SeTiver(icms.Numero("qBCMonoReten")), direita },
            { 0, L"VALOR DO ICMS MONOFÁSICO POR RETENÇÃO", SeTiver(icms.Numero("vICMSMonoReten")), direita } });
    }

    if (reforma.Existe() || total.Tem("ISTot")) {
        y = Titulo(*desenho, y, "TOTAL DO IBS / CBS / IS");
        y = LinhaDeCampos(*desenho, y, { { 0.25, L"VALOR DA CBS", Mostrar(reforma.Numero("gCBS/vCBS")), direita },
            { 0.25, L"VALOR DO IBS UF", Mostrar(reforma.Numero("gIBS/gIBSUF/vIBSUF")), direita },
            { 0.25, L"VALOR DO IBS MUNICÍPIO", Mostrar(reforma.Numero("gIBS/gIBSMun/vIBSMun")), direita },
            { 0, L"VALOR DO IMPOSTO SELETIVO", Mostrar(total.Numero("ISTot/vIS")), direita } });
        if (algum(mono, { "vIBSMono", "vCBSMono", "vIBSMonoReten", "vCBSMonoReten" })) {
            y = LinhaDeCampos(*desenho, y, { { 0.25, L"VALOR DO IBS MONOFÁSICO", Mostrar(mono.Numero("vIBSMono")), direita },
                { 0.25, L"VALOR DA CBS MONOFÁSICA", Mostrar(mono.Numero("vCBSMono")), direita },
                { 0.25, L"VALOR DO IBS MONOFÁSICO POR RETENÇÃO", SeTiver(mono.Numero("vIBSMonoReten")), direita },
                { 0, L"VALOR DA CBS MONOFÁSICA POR RETENÇÃO", SeTiver(mono.Numero("vCBSMonoReten")), direita } });
        }
    }
    return Servicos(y);
}

double Danfe::Servicos(double y)
{
    const Grupo servicos = total.Abrir("ISSQNtot");
    if (!servicos.Existe()) {
        return y;
    }
    y = Titulo(*desenho, y, L"CÁLCULO DO ISSQN");
    return LinhaDeCampos(*desenho, y, { { 0.25, L"INSCRIÇÃO MUNICIPAL", emit.Texto("IM") },
        { 0.25, L"VALOR TOTAL DOS SERVIÇOS", Mostrar(servicos.Numero("vServ")), Lado::Direita },
        { 0.25, L"BASE DE CÁLCULO DO ISSQN", Mostrar(servicos.Numero("vBC")), Lado::Direita },
        { 0, L"VALOR DO ISSQN", Mostrar(servicos.Numero("vISS")), Lado::Direita } });
}

double Danfe::Transporte(double y)
{
    const Grupo transp = nota.Abrir("transp"), empresa = transp.Abrir("transporta");
    const Grupo veiculo = transp.Tem("veicTransp") ? transp.Abrir("veicTransp") : transp.Abrir("reboque");
    const std::vector<Grupo> volumes = transp.Filhos("vol");
    if (!empresa.Existe() && !veiculo.Existe() && volumes.empty() && transp.Texto("modFrete") == "9") {
        return y;
    }
    Decimal quantidade, bruto, liquido;
    for (const Grupo& volume : volumes) {
        quantidade += volume.Numero("qVol");
        bruto += volume.Numero("pesoB");
        liquido += volume.Numero("pesoL");
    }
    const auto texto = [&](const char* campo) { // de todos os volumes, se for o mesmo
        wxString todos;
        for (const Grupo& volume : volumes) {
            const wxString dele = volume.Texto(campo);
            if (!todos.empty() && !dele.empty() && dele != todos) {
                return wxString(L"VÁRIOS");
            }
            todos = todos.empty() ? dele : todos;
        }
        return todos;
    };
    y = Titulo(*desenho, y, "TRANSPORTADOR / VOLUMES TRANSPORTADOS");
    y = LinhaDeCampos(*desenho, y, { { 0.32, L"RAZÃO SOCIAL", empresa.Texto("xNome") },
        { 0.2, L"FRETE POR CONTA", Opcao(transp.Texto("modFrete"), { { "0", L"REMETENTE (CIF)" }, { "1", L"DESTINATÁRIO (FOB)" }, { "2", L"TERCEIROS" },
            { "3", L"PRÓPRIO, DO REMETENTE" }, { "4", L"PRÓPRIO, DO DESTINATÁRIO" }, { "9", L"SEM FRETE" } }) },
        { 0.11, L"CÓDIGO ANTT", veiculo.Texto("RNTC") }, { 0.12, L"PLACA DO VEÍCULO", veiculo.Texto("placa") }, { 0.05, L"UF", veiculo.Texto("UF"), Lado::Centro },
        { 0, L"CNPJ / CPF", DocumentoDe(empresa) } });
    y = LinhaDeCampos(*desenho, y, { { 0.45, L"ENDEREÇO", empresa.Texto("xEnder") }, { 0.3, L"MUNICÍPIO", empresa.Texto("xMun") },
        { 0.05, L"UF", empresa.Texto("UF"), Lado::Centro }, { 0, L"INSCRIÇÃO ESTADUAL", empresa.Texto("IE") } });
    return LinhaDeCampos(*desenho, y, { { 0.12, L"QUANTIDADE", quantidade.Sinal() ? Mostrar(quantidade, 0) : wxString(), Lado::Direita },
        { 0.19, L"ESPÉCIE", texto("esp") },
        { 0.19, L"MARCA", texto("marca") }, { 0.18, L"NUMERAÇÃO", texto("nVol") }, { 0.16, L"PESO BRUTO", SeTiver(bruto, 3), Lado::Direita },
        { 0, L"PESO LÍQUIDO", SeTiver(liquido, 3), Lado::Direita } });
}

wxString Danfe::Informacoes(void) const
{
    const Grupo adicionais = nota.Abrir("infAdic");
    wxString texto;
    const auto mais = [&](const wxString& parte) { texto += (texto.empty() || parte.empty() ? "" : "\n") + parte; };
    mais(adicionais.Texto("infAdFisco"));
    mais(adicionais.Texto("infCpl"));
    for (const Grupo& outra : ide.Filhos("NFref")) {
        const wxString dela = outra.Texto("refNFe");
        mais(dela.empty() ? wxString() : "Nota referenciada: " + ChaveEmGrupos(dela));
    }
    for (const Grupo& observacao : adicionais.Filhos("obsCont")) {
        mais(observacao.Atributo("xCampo") + ": " + observacao.Texto("xTexto"));
    }
    if (por_fora) {
        mais(L"Os preços e os totais deste DANFE já incluem o IBS, a CBS e o Imposto Seletivo, e podem ser diferentes dos campos do XML.");
    }
    return texto;
}

// No espaco dos itens, que e onde ha menos linhas por cima.
void Danfe::Fundo(void)
{
    const bool teste = ide.Texto("tpAmb") == "2", autorizada = !protocolo.Texto("nProt").empty();
    if (cancelada || teste || !autorizada) {
        desenho->Fundo(200, cancelada ? "NOTA CANCELADA" : "SEM VALOR FISCAL", 54);
        desenho->Fundo(222, teste ? (cancelada ? L"SEM VALOR FISCAL, FEITA EM HOMOLOGAÇÃO" : L"EMITIDA EM AMBIENTE DE HOMOLOGAÇÃO") :
            autorizada ? L"" : L"FALTA A AUTORIZAÇÃO DA SEFAZ", 26);
    }
}

std::unique_ptr<ClassDesenho> Danfe::Montar(void)
{
    static const double ALTURA_CABECALHO = IDENTIFICACAO + 3 * LINHA, INFORMACOES = UTIL * 0.65;
    desenho = std::make_unique<ClassDesenho>("DANFE " + chave);
    desenho->NovaPagina();

    // Os dados adicionais ficam no fim da primeira folha. O que nao couber neles continua depois dos itens.
    std::vector<wxString> informacoes = desenho->Quebrar(Informacoes(), INFORMACOES - 1.4, DETALHE);
    const double adicionais = std::min(ADICIONAIS_MAXIMO, std::max(ADICIONAIS_MINIMO, TITULO + 5 + informacoes.size() * DETALHE.Altura()));
    const double alto_adicionais = FIM_DA_FOLHA - adicionais;

    double y = Canhoto(MARGEM);
    const double do_cabecalho = y;
    y = Pessoa(y + ALTURA_CABECALHO);
    y = Local(y, "retirada", L"INFORMAÇÕES DO LOCAL DE RETIRADA");
    y = Local(y, "entrega", L"INFORMAÇÕES DO LOCAL DE ENTREGA");
    y = Transporte(Totais(Fatura(y)));

    double fim = alto_adicionais - 0.5;
    AbrirItens(y, fim);
    y += 1 + TITULO + CABECALHO_ITENS;
    bool primeiro = true; // da folha: vai nela mesmo que nao caiba
    for (const Grupo& det : dets) {
        const Item item = LerItem(det);
        if (y + item.altura > fim && (!primeiro || desenho->Paginas() == 1)) {
            desenho->NovaPagina();
            y = MARGEM + ALTURA_CABECALHO;
            fim = FIM_DA_FOLHA;
            AbrirItens(y, fim);
            y += 1 + TITULO + CABECALHO_ITENS;
            primeiro = true;
        }
        if (!primeiro) {
            desenho->Linha(MARGEM, y, MARGEM + UTIL, y, true);
        }
        DesenharItem(item, y);
        y += item.altura;
        primeiro = false;
    }

    // Dados adicionais
    const size_t cabem = static_cast<size_t>((adicionais - TITULO - 4.5) / DETALHE.Altura());
    std::vector<wxString> resto;
    if (informacoes.size() > cabem) {
        resto.assign(informacoes.begin() + cabem - 1, informacoes.end());
        informacoes.resize(cabem - 1);
        informacoes.push_back(L"(continua no fim da última folha)");
    }
    const int ultima = desenho->Paginas() - 1;
    desenho->IrPara(0);
    const double quadro = Titulo(*desenho, alto_adicionais - 1, "DADOS ADICIONAIS");
    Preencher(*desenho, MARGEM, quadro, INFORMACOES, FIM_DA_FOLHA - quadro, L"INFORMAÇÕES COMPLEMENTARES", wxString());
    Preencher(*desenho, MARGEM + INFORMACOES, quadro, UTIL - INFORMACOES, FIM_DA_FOLHA - quadro, "RESERVADO AO FISCO", wxString());
    Linhas(*desenho, MARGEM + 0.7, quadro + 3, INFORMACOES - 1.4, informacoes, DETALHE);
    desenho->IrPara(ultima);
    while (!resto.empty()) { // em uma folha so delas, para nao cortar o quadro dos itens
        desenho->NovaPagina();
        const double alto = Titulo(*desenho, MARGEM + ALTURA_CABECALHO, L"CONTINUAÇÃO DAS INFORMAÇÕES COMPLEMENTARES");
        const size_t nesta = std::min(resto.size(), static_cast<size_t>((FIM_DA_FOLHA - alto - 2) / DETALHE.Altura()));
        desenho->Quadro(MARGEM, alto, UTIL, FIM_DA_FOLHA - alto);
        Linhas(*desenho, MARGEM + 0.7, alto + 1, UTIL - 1.4, std::vector<wxString>(resto.begin(), resto.begin() + nesta), DETALHE);
        resto.erase(resto.begin(), resto.begin() + nesta);
    }

    // So agora se sabe quantas folhas sao.
    for (folha = 1; folha <= desenho->Paginas(); folha++) {
        desenho->IrPara(folha - 1);
        Cabecalho(folha == 1 ? do_cabecalho : MARGEM);
        Fundo();
    }
    return std::move(desenho);
}

std::unique_ptr<ClassDesenho> ClassDanfe::Desenhar(const std::string& xml, const wxImage& logotipo, bool cancelada)
{
    return Danfe(xml, logotipo, cancelada).Montar();
}

// ---- Carta de correcao e cancelamento. Eles nao tem um modelo oficial.

wxString ClassDanfe::Valor(const wxString& numero)
{
    Decimal valor;
    return Decimal::Ler(numero, valor) ? Mostrar(valor) : numero;
}

std::unique_ptr<ClassDesenho> ClassDanfe::DesenharEvento(const std::string& xml, const std::string& evento)
{
    const Documento da_nota(xml), do_evento(evento);
    const Grupo nota = da_nota.Achar("infNFe").Existe() ? da_nota.Achar("infNFe") : da_nota.Achar("NFe").Abrir("infNFe");
    const Grupo ide = nota.Abrir("ide"), emit = nota.Abrir("emit"), dest = nota.Abrir("dest"), endereco = emit.Abrir("enderEmit");
    const Grupo pedido = do_evento.Achar("infEvento").Existe() ? do_evento.Achar("infEvento") : do_evento.Achar("evento").Abrir("infEvento");
    const Grupo retorno = do_evento.Achar("retEvento").Abrir("infEvento");
    if (!nota.Existe() || !pedido.Existe()) {
        throw ERPException(L"O XML não é o de um evento da NF-e.");
    }
    const bool carta = pedido.Texto("tpEvento") == "110110";
    const wxString chave = pedido.Texto("chNFe"), nome = carta ? L"CARTA DE CORREÇÃO ELETRÔNICA" : L"CANCELAMENTO DA NF-E";
    auto desenho = std::make_unique<ClassDesenho>(nome + " " + chave);
    desenho->NovaPagina();

    double y = MARGEM;
    desenho->Quadro(MARGEM, y, UTIL, 16);
    desenho->Texto(MARGEM, y + 2.5, UTIL, nome, { 15, true }, Lado::Centro);
    desenho->Texto(MARGEM, y + 9.5, UTIL, L"Não é documento fiscal. Serve só para informar o que foi registrado na Sefaz.", VALOR, Lado::Centro);
    y = Titulo(*desenho, y + 16, "NOTA FISCAL");
    desenho->Quadro(MARGEM, y, UTIL, 21);
    desenho->CodigoDeBarras(MARGEM + 57.5, y + 2, 85, 11, chave);
    desenho->Texto(MARGEM, y + 14.8, UTIL, ChaveEmGrupos(chave), { 10, true }, Lado::Centro);
    y = LinhaDeCampos(*desenho, y + 21, { { 0.1, L"MODELO", ide.Texto("mod"), Lado::Centro }, { 0.1, L"SÉRIE", Serie(ide), Lado::Centro },
        { 0.2, L"NÚMERO", NumeroDaNota(ide), Lado::Centro }, { 0.2, L"DATA DE EMISSÃO", Data(ide.Texto("dhEmi")), Lado::Centro },
        { 0, L"VALOR TOTAL DA NOTA", Mostrar(nota.Tem("total/vNFTot") ? nota.Numero("total/vNFTot") : nota.Numero("total/ICMSTot/vNF")), Lado::Direita } });
    y = Titulo(*desenho, y, "EMITENTE");
    y = LinhaDeCampos(*desenho, y, { { 0.5, L"NOME / RAZÃO SOCIAL", emit.Texto("xNome") }, { 0.25, L"CNPJ / CPF", DocumentoDe(emit) },
        { 0, L"INSCRIÇÃO ESTADUAL", emit.Texto("IE") } });
    y = LinhaDeCampos(*desenho, y, { { 0.5, L"ENDEREÇO", Rua(endereco) },
        { 0.35, L"MUNICÍPIO", endereco.Texto("xMun") + "/" + endereco.Texto("UF") }, { 0, L"FONE", Fone(endereco.Texto("fone")) } });
    y = Titulo(*desenho, y, L"DESTINATÁRIO");
    y = LinhaDeCampos(*desenho, y, { { 0.5, L"NOME / RAZÃO SOCIAL", dest.Texto("xNome") }, { 0.25, L"CNPJ / CPF", DocumentoDe(dest) },
        { 0, L"INSCRIÇÃO ESTADUAL", dest.Texto("IE") } });

    y = Titulo(*desenho, y, carta ? L"CARTA DE CORREÇÃO" : L"CANCELAMENTO");
    const wxString quando = retorno.Texto("dhRegEvento"), protocolo = retorno.Texto("nProt"), feito = pedido.Texto("dhEvento");
    y = LinhaDeCampos(*desenho, y, { { 0.12, L"SEQUÊNCIA", pedido.Texto("nSeqEvento"), Lado::Centro },
        { 0.24, L"DATA E HORA", Data(feito) + " " + Hora(feito), Lado::Centro },
        { 0.24, L"REGISTRO NA SEFAZ", Data(quando) + " " + Hora(quando), Lado::Centro },
        { 0, L"PROTOCOLO", protocolo.empty() ? wxString("sem registro na Sefaz") : protocolo } });
    if (!retorno.Texto("xMotivo").empty()) {
        y = LinhaDeCampos(*desenho, y, { { 1, L"SITUAÇÃO", retorno.Texto("cStat") + " - " + retorno.Texto("xMotivo") } });
    }

    const Grupo detalhes = pedido.Abrir("detEvento");
    const Fonte fonte = { 10 };
    y = Titulo(*desenho, y, carta ? L"CORREÇÃO A SER CONSIDERADA" : L"JUSTIFICATIVA");
    const std::vector<wxString> linhas = desenho->Quebrar(detalhes.Texto(carta ? "xCorrecao" : "xJust"), UTIL - 4, fonte);
    const double altura = std::max(carta ? 40.0 : 20.0, linhas.size() * fonte.Altura() + 4);
    desenho->Quadro(MARGEM, y, UTIL, altura);
    Linhas(*desenho, MARGEM + 2, y + 2, UTIL - 4, linhas, fonte);
    y += altura;
    if (carta) {
        y = Titulo(*desenho, y, L"CONDIÇÕES DE USO");
        const std::vector<wxString> condicoes = desenho->Quebrar(detalhes.Texto("xCondUso"), UTIL - 4, VALOR);
        desenho->Quadro(MARGEM, y, UTIL, condicoes.size() * VALOR.Altura() + 4);
        Linhas(*desenho, MARGEM + 2, y + 2, UTIL - 4, condicoes, VALOR);
    }
    if (pedido.Texto("tpAmb") == "2") {
        desenho->Fundo(230, "SEM VALOR FISCAL", 54);
        desenho->Fundo(252, L"FEITA EM AMBIENTE DE HOMOLOGAÇÃO", 26);
    }
    return desenho;
}
