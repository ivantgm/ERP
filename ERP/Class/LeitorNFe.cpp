#include "LeitorNFe.h"
#include "ClassException.h"
#include "ClassMascara.h"
#include <wx/log.h>
#include <wx/mstream.h>
#include <algorithm>

namespace LeitorNFe
{

// ---- XML

std::vector<Grupo> Grupo::Filhos(const wxString& nome) const
{
    std::vector<Grupo> filhos;
    for (const wxXmlNode* filho = no ? no->GetChildren() : nullptr; filho; filho = filho->GetNext()) {
        if (filho->GetType() == wxXML_ELEMENT_NODE && (nome.empty() || filho->GetName() == nome)) {
            filhos.push_back(Grupo(filho));
        }
    }
    return filhos;
}

Grupo Grupo::Abrir(const wxString& caminho) const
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

wxString Grupo::Texto(const wxString& caminho) const
{
    const Grupo campo = Abrir(caminho);
    return campo.no ? campo.no->GetNodeContent().Strip(wxString::both) : wxString();
}

Decimal Grupo::Numero(const wxString& caminho) const
{
    Decimal numero;
    return Decimal::Ler(Texto(caminho), numero) ? numero : Decimal();
}

Documento::Documento(const std::string& texto)
{
    const wxLogNull sem_log;
    wxMemoryInputStream entrada(texto.data(), texto.size());
    if (texto.empty() || !xml.Load(entrada)) {
        throw ERPException(L"O XML da nota não pôde ser lido.");
    }
}

Grupo Documento::Achar(const wxString& nome) const
{
    const Grupo raiz(xml.GetRoot());
    return raiz.Nome() == nome ? raiz : raiz.Abrir(nome);
}

// ---- Nota

Comercial& Comercial::operator+=(const Comercial& outro)
{
    produto += outro.produto;
    desconto += outro.desconto;
    frete += outro.frete;
    seguro += outro.seguro;
    outras += outro.outras;
    return *this;
}

// O que a nota soma ao total: no regime comum, no monofasico e o Seletivo.
static Decimal TributosPorFora(const Grupo& det)
{
    const Grupo reforma = det.Abrir("imposto/IBSCBS");
    return reforma.Numero("gIBSCBS/vIBS") + reforma.Numero("gIBSCBS/gCBS/vCBS") + reforma.Numero("gIBSCBSMono/vTotIBSMonoItem") +
        reforma.Numero("gIBSCBSMono/vTotCBSMonoItem") + det.Numero("imposto/IS/vIS");
}

Nota::Nota(const std::string& texto)
    : xml(texto), nota(xml.Achar("infNFe").Existe() ? xml.Achar("infNFe") : xml.Achar("NFe").Abrir("infNFe")), ide(nota.Abrir("ide")), emit(nota.Abrir("emit")),
    dest(nota.Abrir("dest")), total(nota.Abrir("total")), suplemento(xml.Achar("infNFeSupl").Existe() ? xml.Achar("infNFeSupl") :
    xml.Achar("NFe").Abrir("infNFeSupl")), protocolo(xml.Achar("protNFe").Abrir("infProt")), chave(nota.Atributo("Id").Mid(3)), dets(nota.Filhos("det"))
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

// Os tributos incidem tambem sobre o frete e as outras despesas, e o desconto os diminui: cada um leva a sua parte. O
// que sobrar dos arredondamentos fica no produto, para a soma dar o que foi cobrado.
Comercial Nota::Valores(const Grupo& det) const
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

Comercial Nota::Soma(void) const
{
    const Grupo icms = total.Abrir("ICMSTot");
    Comercial soma = { icms.Numero("vProd"), icms.Numero("vDesc"), icms.Numero("vFrete"), icms.Numero("vSeg"), icms.Numero("vOutro") };
    if (por_fora) {
        soma = Comercial();
        for (const Grupo& det : dets) {
            if (det.Texto("prod/indTot") != "0") {
                soma += Valores(det);
            }
        }
    }
    return soma;
}

Decimal Nota::Total(void) const
{
    return total.Tem("vNFTot") ? total.Numero("vNFTot") : total.Numero("ICMSTot/vNF");
}

// ---- Como cada valor aparece

wxString Mostrar(const Decimal& valor, int casas, int maximo)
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

wxString Data(const wxString& iso)
{
    return iso.length() < 10 ? wxString() : iso.Mid(8, 2) + "/" + iso.Mid(5, 2) + "/" + iso.Left(4);
}

wxString Hora(const wxString& iso)
{
    return iso.Mid(11, 8);
}

wxString Mascarar(const wxString& texto, std::initializer_list<const char*> mascaras)
{
    ClassMascara::Json no = { { "tipo", "texto" }, { "mascaras", ClassMascara::Json::array() } };
    for (const char* mascara : mascaras) {
        no["mascaras"].push_back(mascara);
    }
    return ClassMascara(no).Mostrar(texto);
}

wxString DocumentoDe(const Grupo& pessoa)
{
    static const ClassMascara mascara(ClassMascara::Json{ { "tipo", "cpf-cnpj" } });
    for (const char* campo : { "CNPJ", "CPF" }) {
        if (!pessoa.Texto(campo).empty()) {
            return mascara.Mostrar(pessoa.Texto(campo));
        }
    }
    return pessoa.Texto("idEstrangeiro");
}

wxString NumeroDaNota(const Grupo& ide)
{
    const wxString numero = ide.Texto("nNF").Pad(9 - std::min<size_t>(9, ide.Texto("nNF").length()), '0', false);
    return numero.Left(3) + "." + numero.Mid(3, 3) + "." + numero.Mid(6);
}

wxString Serie(const Grupo& ide)
{
    return ide.Texto("serie").Pad(3 - std::min<size_t>(3, ide.Texto("serie").length()), '0', false);
}

wxString ChaveEmGrupos(const wxString& chave)
{
    wxString texto;
    for (size_t i = 0; i < chave.length(); i += 4) {
        texto += (i ? " " : "") + chave.Mid(i, 4);
    }
    return texto;
}

wxString Rua(const Grupo& endereco)
{
    const wxString complemento = endereco.Texto("xCpl");
    return endereco.Texto("xLgr") + ", " + endereco.Texto("nro") + (complemento.empty() ? wxString() : " - " + complemento);
}

}
