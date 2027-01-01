#include "ClassNFCe.h"
#include "ClassSefaz.h"
#include "Decimal.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <algorithm>
#include <iterator>

using Json = ClassNFCe::Json;

static const int SEM_CLIENTE = 10000, MAXIMO = 200000; // em reais: a partir deles, com o CPF ou o CNPJ, e so em NF-e

// Homologacao: o do QR Code e o da consulta pela chave, que sai escrito no DANFE. Da lista do projeto sped-nfe, em 28/12/2026.
static const struct { const char* uf; const char* qrcode; const char* consulta; } ENDERECOS[] = {
    { "AC", "http://www.hml.sefaznet.ac.gov.br/nfce/qrcode",
        "www.sefaznet.ac.gov.br/nfce/consulta" },
    { "AL", "http://nfce.sefaz.al.gov.br/QRCode/consultarNFCe.jsp",
        "www.sefaz.al.gov.br/nfce/consulta" },
    { "AM", "https://sistemas.sefaz.am.gov.br/nfceweb-hom/consultarNFCe.jsp",
        "www.sefaz.am.gov.br/nfce/consulta" },
    { "AP", "https://www.sefaz.ap.gov.br/nfcehml/nfce.php",
        "www.sefaz.ap.gov.br/nfce/consulta" },
    { "BA", "http://hnfe.sefaz.ba.gov.br/servicos/nfce/qrcode.aspx",
        "http://hinternet.sefaz.ba.gov.br/nfce/consulta" },
    { "CE", "http://nfceh.sefaz.ce.gov.br/pages/ShowNFCe.html",
        "www.sefaz.ce.gov.br/nfce/consulta" },
    { "DF", "http://dec.fazenda.df.gov.br/ConsultarNFCe.aspx",
        "www.fazenda.df.gov.br/nfce/consulta" },
    { "ES", "http://homologacao.sefaz.es.gov.br/ConsultaNFCe/qrcode.aspx",
        "www.sefaz.es.gov.br/nfce/consulta" },
    { "GO", "https://nfewebhomolog.sefaz.go.gov.br/nfeweb/sites/nfce/danfeNFCe",
        "www.nfce.go.gov.br/post/ver/214413/consulta-nfc-e-homologacao" },
    { "MA", "http://www.hom.nfce.sefaz.ma.gov.br/portal/consultarNFCe.jsp",
        "www.sefaz.ma.gov.br/nfce/consulta" },
    { "MG", "https://portalsped.fazenda.mg.gov.br/portalnfce/sistema/qrcode.xhtml",
        "https://hportalsped.fazenda.mg.gov.br/portalnfce" },
    { "MS", "http://www.dfe.ms.gov.br/nfce/qrcode",
        "http://www.dfe.ms.gov.br/nfce/consulta" },
    { "MT", "http://homologacao.sefaz.mt.gov.br/nfce/consultanfce",
        "http://homologacao.sefaz.mt.gov.br/nfce/consultanfce" },
    { "PA", "https://appnfc.sefa.pa.gov.br/portal-homologacao/view/consultas/nfce/nfceForm.seam",
        "www.sefa.pa.gov.br/nfce/consulta" },
    { "PB", "http://www.sefaz.pb.gov.br/nfcehom",
        "www.sefaz.pb.gov.br/nfcehom" },
    { "PE", "http://nfcehomolog.sefaz.pe.gov.br/nfce/consulta",
        "nfce.sefaz.pe.gov.br/nfce/consulta" },
    { "PI", "http://www.sefaz.pi.gov.br/nfce/qrcode",
        "www.sefaz.pi.gov.br/nfce/consulta" },
    { "PR", "http://www.fazenda.pr.gov.br/nfce/qrcode",
        "http://www.fazenda.pr.gov.br/nfce/consulta" },
    { "RJ", "http://www4.fazenda.rj.gov.br/consultaNFCe/QRCode",
        "www.fazenda.rj.gov.br/nfce/consulta" },
    { "RN", "http://hom.nfce.set.rn.gov.br/consultarNFCe.aspx",
        "www.set.rn.gov.br/nfce/consulta" },
    { "RO", "http://www.nfce.sefin.ro.gov.br/consultanfce/consulta.jsp",
        "www.sefin.ro.gov.br/nfce/consulta" },
    { "RR", "http://200.174.88.103:8080/nfce/servlet/qrcode",
        "www.sefaz.rr.gov.br/nfce/consulta" },
    { "RS", "https://www.sefaz.rs.gov.br/NFCE/NFCE-COM.aspx",
        "www.sefaz.rs.gov.br/nfce/consulta" },
    { "SC", "https://hom.sat.sef.sc.gov.br/nfce/consulta",
        "https://hom.sat.sef.sc.gov.br/nfce/consulta" },
    { "SE", "http://www.hom.nfe.se.gov.br/nfce/qrcode",
        "http://www.hom.nfe.se.gov.br/nfce/consulta" },
    { "SP", "https://www.homologacao.nfce.fazenda.sp.gov.br/qrcode",
        "https://www.homologacao.nfce.fazenda.sp.gov.br/NFCeConsultaPublica" },
    { "TO", "http://homologacao.sefaz.to.gov.br/nfce/qrcode",
        "http://homologacao.sefaz.to.gov.br/nfce/consulta.jsf" },
};

static wxString Texto(const Json& objeto, const char* campo)
{
    return TextoDoJson(objeto.at(campo)).Strip(wxString::both);
}

static wxString Reais(int valor)
{
    return wxString::Format("R$ %d.%03d,00", valor / 1000, valor % 1000);
}

// So os feriados nacionais contam. Os da tabela feriado sao os dos bancos, e tem dias, como o Carnaval, que a Sefaz pode nao
// aceitar: com menos feriados, o prazo no maximo sai antes do que poderia.
static bool DiaUtil(const wxDateTime& dia)
{
    static const wxString FERIADOS = "01-01 04-21 05-01 09-07 10-12 11-02 11-15 11-20 12-25";
    return dia.GetWeekDay() != wxDateTime::Sat && dia.GetWeekDay() != wxDateTime::Sun && !FERIADOS.Contains(dia.Format("%m-%d"));
}

wxDateTime ClassNFCe::Prazo(const wxString& uf, const wxString& contingencia)
{
    wxDateTime prazo;
    if (!prazo.ParseISOCombined(contingencia.Left(19), ' ')) {
        throw ERPException(L"A nota não tem a data e a hora da contingência.");
    }
    // PE: www.sefaz.pe.gov.br, Contingencia da NFC-e. PR: sped.fazenda.pr.gov.br/NFCe/Pagina/Contingencia e NPF 100/2014, item 3.5.
    // Nos outros, a regra nacional, do Ajuste SINIEF 19/2016. Consultado em 31/12/2026.
    if (uf == "PE" || uf == "PR") {
        return prazo + wxTimeSpan::Hours(24);
    }
    do {
        prazo += wxDateSpan::Day();
    } while (!DiaUtil(prazo));
    return prazo.SetHour(23).SetMinute(59).SetSecond(59);
}

wxString ClassNFCe::PrazoNaTela(const wxDateTime& prazo)
{
    return prazo.Format(prazo.FormatISOTime() == "23:59:59" ? L"%d/%m/%Y" : L"%d/%m/%Y às %H:%M");
}

void ClassNFCe::Conferir(ClassDatabase& database, const Json& nota, const wxString& contingencia)
{
    const DataSet natureza = database.Execute("SELECT finalidade, entrada_saida FROM natureza_operacao WHERE id = " +
        database.Escapar(Texto(nota.at("natureza"), "id")));
    if (!natureza.linhas.empty() && (natureza.linhas[0][0] != "1" || natureza.linhas[0][1] != "S")) {
        throw ERPException(L"A NFC-e é só para venda. Esta natureza da operação é de entrada, ou tem outra finalidade, e precisa de uma NF-e.");
    }
    const wxString data = Texto(nota, "data_emissao").Left(10);
    if (!contingencia.empty() && data != contingencia.Left(10)) {
        throw ERPException(wxString::Format(L"Esta NFC-e foi entregue ao cliente em %s, e a data da emissão não pode mudar. Volte para essa data.",
            DataNaTela(contingencia.Left(10).utf8_string())));
    }
    if (contingencia.empty() && data != wxDateTime::Now().FormatISODate()) {
        throw ERPException(L"A NFC-e só pode sair com a data de hoje. Clique em Editar, mude a emissão e grave: o ERP calcula de novo os impostos.");
    }

    const wxString presenca = Texto(nota, "presenca"), frete = Texto(nota.at("transporte"), "mod_frete");
    const bool entrega = presenca == "4";
    if (presenca != "1" && presenca != "5" && !entrega) {
        throw ERPException(L"A NFC-e é para a venda na loja, fora da loja com o cliente presente, ou com entrega em casa. Acerte o campo Atendimento, "
            L"ou use uma NF-e.");
    }
    if (nota.at("consumidor_final") != true) {
        throw ERPException(L"A NFC-e é só para o consumidor final. Marque o campo Consumidor final, ou use uma NF-e.");
    }
    if (!entrega && frete != "9") {
        throw ERPException(L"A NFC-e só tem frete na entrega em casa. Na aba Frete, escolha Sem frete, ou mude o campo Atendimento.");
    }
    if (nota.at("entrega").at("outro") == true || nota.at("retirada").at("outro") == true) {
        throw ERPException(L"A NFC-e não tem outro local de entrega nem de retirada. Na entrega em casa, o endereço é o da aba Cliente.");
    }
    const Json& itens = nota.at("itens");
    if (!nota.at("referencias").empty() || std::any_of(itens.begin(), itens.end(), [](const Json& item) { return !Texto(item, "ref_chave").empty(); })) {
        throw ERPException(L"A NFC-e não pode se referir a outra nota. Apague a nota de origem, dos itens e da aba Referências, ou use uma NF-e.");
    }

    const Json& cliente = nota.at("destinatario");
    const Decimal total = Decimal::DoJson(nota.at("totais").at("v_total"));
    if (Texto(cliente, "indicador_ie") == "1") {
        throw ERPException(L"O cliente é contribuinte do ICMS, e a venda para ele precisa ser em NF-e.");
    }
    if (!(total < MAXIMO)) {
        throw ERPException(wxString::Format(L"A partir de %s, a venda precisa ser em NF-e.", Reais(MAXIMO)));
    }
    if (Texto(cliente, "cpf_cnpj").empty() && (entrega || !(total < SEM_CLIENTE))) {
        throw ERPException(entrega ? wxString(L"Na entrega em casa, a NFC-e precisa do CPF ou do CNPJ do cliente, na aba dos dados dele.") :
            wxString::Format(L"A partir de %s, a NFC-e precisa do CPF ou do CNPJ do cliente, na aba dos dados dele.", Reais(SEM_CLIENTE)));
    }
    if (entrega) {
        for (const auto& campo : std::initializer_list<std::pair<const char*, const wchar_t*>>{ { "nome", L"o nome" }, { "rua", L"a rua" },
                { "bairro", L"o bairro" } }) {
            if (Texto(cliente, campo.first).empty()) {
                throw ERPException(wxString::Format(L"Na entrega em casa, a NFC-e precisa do endereço. Falta %s do cliente, na aba dos dados dele.", campo.second));
            }
        }
        if (Texto(cliente.at("municipio"), "id").empty()) {
            throw ERPException(L"Na entrega em casa, a NFC-e precisa do endereço. Falta o município do cliente, na aba dos dados dele.");
        }
    }

    Decimal pago;
    bool sem_pagamento = false;
    for (const Json& pagamento : nota.at("pagamentos")) {
        pago += Decimal::DoJson(pagamento.at("valor"));
        sem_pagamento = sem_pagamento || Texto(pagamento, "forma") == "90";
    }
    if (!sem_pagamento && pago < total) {
        throw ERPException(wxString::Format(L"Os pagamentos somam R$ %s, e o total da nota é R$ %s. Acerte a aba Pagamento.",
            FormatarNumero(pago.Texto(2), 2), FormatarNumero(total.Texto(2), 2)));
    }
}

std::string ClassNFCe::Suplemento(const std::string& info, const wxString& uf, const ClassCertificado& certificado)
{
    const auto endereco = std::find_if(std::begin(ENDERECOS), std::end(ENDERECOS), [&](const auto& um) { return uf == um.uf; });
    if (endereco == std::end(ENDERECOS)) {
        throw ERPException(wxString::Format(L"O ERP não tem o endereço do QR Code do estado \"%s\".", uf));
    }
    const auto tag = [&](const char* nome) { return ClassSefaz::Tag(info, nome).utf8_string(); };
    const size_t id = info.find(" Id=\"NFe") + 8;
    std::string parametros = info.substr(id, 44) + "|3|" + tag("tpAmb");
    if (tag("tpEmis") == "9") { // a Sefaz ainda nao tem a nota: quem ler o QR Code confere estes dados
        const std::string cliente = ClassSefaz::Elemento(info, "dest");
        const wxString cnpj = ClassSefaz::Tag(cliente, "CNPJ"), cpf = ClassSefaz::Tag(cliente, "CPF");
        parametros += "|" + tag("dhEmi").substr(8, 2) + "|" + tag("vNF") + "|" + (!cnpj.empty() ? "1" : !cpf.empty() ? "2" : "") + "|" +
            (cnpj + cpf).utf8_string();
        parametros += "|" + certificado.Assinar(parametros);
    }
    return std::string("<infNFeSupl><qrCode>") + endereco->qrcode + "?p=" + parametros + "</qrCode><urlChave>" + endereco->consulta +
        "</urlChave></infNFeSupl>";
}
