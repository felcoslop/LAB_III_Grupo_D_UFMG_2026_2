"""Diagramas de blocos do relatório final no Excalidraw, no mesmo estilo dos mapas conceituais
(fonte Excalifont, traço à mão e as cores da paleta do Excalidraw):
alimentação (eletrico_alimentacao), tratamento das leituras (fw_sensores), ciclo do rastreador
(fw_rastreador_ciclo) e cinemática (fw_cinematica).
Gera o esqueleto de cada cena em JSON; o diagramas.sh desenha com o Excalidraw 0.18, igual aos mapas.
Uso: python3 diagramas_excalidraw.py PASTA_DE_SAIDA

Hierarquia: título (28) > subtítulo (18, cinza) > rótulo de grupo (19) > título do bloco (20, na cor do
grupo) > detalhe do bloco (16, preto, logo abaixo do título) > rótulo de seta (15)."""
import json, os, sys

OUT = sys.argv[1]
# paleta do Excalidraw: traço, fundo de destaque e fundo do grupo
PAL = {'verm': ('#e03131', '#ffc9c9', '#fff5f5'), 'azul': ('#1971c2', '#a5d8ff', '#e7f5ff'),
       'verde': ('#2f9e44', '#b2f2bb', '#ebfbee'), 'lar': ('#f08c00', '#ffec99', '#fff9db'),
       'roxo': ('#9c36b5', '#eebefa', '#f8f0fc'), 'cinza': ('#495057', '#e9ecef', '#f8f9fa')}
TINTA, DETALHE, SUAVE = '#1e1e1e', '#343a40', '#868e96'


class Cena:
    def __init__(s):
        s.el = []
        s.k = 0

    def _id(s):
        s.k += 1
        return 'e%d' % s.k

    def texto(s, x, y, t, fs=16, cor=TINTA):
        s.el.append({'type': 'text', 'id': s._id(), 'x': x, 'y': y, 'text': t, 'fontSize': fs, 'strokeColor': cor,
                     'fontFamily': 5})

    def centro(s, cx, y, t, fs=16, cor=TINTA):
        larg = max(len(l) for l in t.split('\n')) * fs * 0.52
        s.texto(cx - larg / 2, y, t, fs, cor)

    def titulo(s, W, t, sub):
        s.centro(W / 2, 0, t, 28, TINTA)
        s.centro(W / 2, 40, sub, 18, SUAVE)

    def grupo(s, x, y, w, h, cor, rot, lx=16):
        c, _, f = PAL[cor]
        s.el.append({'type': 'rectangle', 'id': s._id(), 'x': x, 'y': y, 'width': w, 'height': h,
                     'roundness': {'type': 3}, 'strokeColor': c, 'backgroundColor': f, 'fillStyle': 'solid',
                     'strokeWidth': 1, 'strokeStyle': 'dashed', 'roughness': 1})
        s.texto(x + lx, y + 10, rot, 19, c)

    def no(s, x, y, w, h, cor, tit, det=(), destaque=False):
        c, bg, _ = PAL[cor]
        r = {'type': 'rectangle', 'id': s._id(), 'x': x, 'y': y, 'width': w, 'height': h, 'roundness': {'type': 3},
             'strokeColor': c, 'backgroundColor': bg if destaque else '#ffffff', 'fillStyle': 'solid',
             'strokeWidth': 2, 'roughness': 1}
        s.el.append(r)
        # título e detalhe como um bloco só, centrado na caixa: título na cor do grupo e detalhe em preto
        th, lh = 34, 20
        dh = len(det) * lh + 10 if det else 0
        y0 = y + (h - th - dh) / 2
        s.el.append({'type': 'rectangle', 'id': s._id(), 'x': x + 6, 'y': y0, 'width': w - 12, 'height': th,
                     'strokeColor': 'transparent', 'backgroundColor': 'transparent', 'fillStyle': 'solid',
                     'strokeWidth': 1, 'roughness': 0,
                     'label': {'text': tit, 'fontSize': 20, 'strokeColor': c, 'fontFamily': 5}})
        if det:
            s.el.append({'type': 'rectangle', 'id': s._id(), 'x': x + 6, 'y': y0 + th - 4, 'width': w - 12, 'height': dh,
                         'strokeColor': 'transparent', 'backgroundColor': 'transparent', 'fillStyle': 'solid',
                         'strokeWidth': 1, 'roughness': 0,
                         'label': {'text': '\n'.join(det), 'fontSize': 16, 'strokeColor': TINTA, 'fontFamily': 5}})

    def seta(s, pts, cor='cinza', rot=None, tracejado=False, duas=False, larg=2, curva=False, rpos=None):
        c = PAL[cor][0] if cor in PAL else cor
        x0, y0 = pts[0]
        e = {'type': 'arrow', 'id': s._id(), 'x': x0, 'y': y0, 'points': [[px - x0, py - y0] for px, py in pts],
             'strokeColor': c, 'strokeWidth': larg, 'roughness': 1, 'endArrowhead': 'arrow',
             'startArrowhead': 'arrow' if duas else None}
        if tracejado:
            e['strokeStyle'] = 'dashed'
        if curva:
            e['roundness'] = {'type': 2}
        if rot and not rpos:
            e['label'] = {'text': rot, 'fontSize': 15, 'strokeColor': c, 'fontFamily': 5}
        s.el.append(e)
        if rot and rpos:
            s.texto(rpos[0], rpos[1], rot, 15, c)

    def legenda(s, x, y, itens):
        for cor, tipo, t in itens:
            c = PAL[cor][0]
            if tipo == 'caixa':
                s.el.append({'type': 'rectangle', 'id': s._id(), 'x': x, 'y': y, 'width': 30, 'height': 20,
                             'roundness': {'type': 3}, 'strokeColor': c, 'backgroundColor': '#ffffff',
                             'fillStyle': 'solid', 'strokeWidth': 2, 'roughness': 1})
            else:
                e = {'type': 'line', 'id': s._id(), 'x': x, 'y': y + 10, 'points': [[0, 0], [30, 0]], 'strokeColor': c,
                     'strokeWidth': 2, 'roughness': 1}
                if tipo == 'trac':
                    e['strokeStyle'] = 'dashed'
                s.el.append(e)
            s.texto(x + 40, y, t, 16, DETALHE)
            x += 40 + len(t) * 8.6 + 40

    def grava(s, nome):
        json.dump(s.el, open(os.path.join(OUT, nome + '.json'), 'w', encoding='utf8'), ensure_ascii=False)


# ============================================================ alimentação
def alimentacao():
    c = Cena()
    c.titulo(1180, 'Alimentação do robô', 'Potência e lógica em circuitos separados, ligados só pelo terra comum')
    c.grupo(0, 90, 1180, 240, 'verm', 'Circuito de potência (12 V)')
    c.no(20, 140, 180, 120, 'verm', 'Bateria 3S', ['3 × LG 3200', '11,1 V nominais'])
    c.no(260, 140, 170, 120, 'verm', 'BMS 3S', ['20 A', 'proteção'])
    c.no(490, 140, 180, 120, 'verm', 'Chave', ['liga/desliga', 'dos motores'])
    c.no(730, 140, 180, 120, 'verm', 'Ponte H', ['HW-956', 'VM de 3 a 18 V'], destaque=True)
    c.no(980, 120, 180, 82, 'verm', 'Motor esquerdo', ['JGB37-520'])
    c.no(980, 220, 180, 82, 'verm', 'Motor direito', ['JGB37-520'])
    c.seta([(200, 200), (258, 200)], 'verm', 'B+/B−', rpos=(207, 166))
    c.seta([(430, 200), (488, 200)], 'verm', 'P+', rpos=(450, 166))
    c.seta([(670, 200), (728, 200)], 'verm', 'VM', rpos=(686, 166))
    c.seta([(910, 180), (978, 162)], 'verm', 'saída A', rpos=(915, 140))
    c.seta([(910, 222), (978, 260)], 'verm', 'saída B', rpos=(912, 262))
    c.seta([(345, 260), (345, 300), (800, 300), (800, 262)], 'verm', 'P− direto ao GND da ponte H', rpos=(445, 304))
    c.grupo(0, 380, 1180, 262, 'azul', 'Circuito lógico (3,3 V)')
    c.no(20, 440, 180, 120, 'azul', 'Célula 18650', ['íon de lítio', '3,0 a 4,2 V'])
    c.no(260, 440, 200, 120, 'azul', 'Battery Shield V3', ['chave da lógica', 'saída USB-A'])
    c.no(520, 440, 170, 120, 'azul', 'Cabo USB', ['USB-A para', 'USB-C'])
    c.no(750, 440, 170, 120, 'azul', 'Extensora', ['jumper em 3,3 V', 'saída única'])
    c.no(980, 415, 180, 85, 'azul', 'ESP32', ['DevKit V1'], destaque=True)
    c.no(980, 515, 180, 112, 'azul', 'Sensores', ['VL53L0X', 'TCRT5000', 'DIP e botão'])
    c.seta([(200, 500), (258, 500)], 'azul', '3,7 V', rpos=(207, 466))
    c.seta([(460, 500), (518, 500)], 'azul', '5 V', rpos=(476, 466))
    c.seta([(690, 500), (748, 500)], 'azul', '5 V', rpos=(706, 466))
    c.seta([(920, 485), (978, 458)], 'azul', '3,3 V', rpos=(932, 446))
    c.seta([(920, 525), (978, 560)], 'azul', '3,3 V', rpos=(918, 562))
    c.seta([(850, 262), (850, 438)], 'cinza', tracejado=True, duas=True)
    c.texto(690, 336, 'terra comum (GND)', 17, DETALHE)
    c.seta([(1070, 413), (1070, 370), (895, 370), (895, 262)], 'roxo', tracejado=True)
    c.texto(925, 339, 'IN1 a IN4 (PWM)', 17, PAL['roxo'][0])
    c.legenda(10, 672, [('verm', 'caixa', 'potência dos motores'), ('azul', 'caixa', 'lógica, ESP32 e sensores'),
                        ('cinza', 'trac', 'terra comum'), ('roxo', 'trac', 'sinal de controle')])
    c.grava('eletrico_alimentacao')


# ============================================================ tratamento das leituras
def sensores():
    c = Cena()
    c.titulo(1000, 'Tratamento de cada leitura dos sensores de distância',
             'Sete etapas em sequência; cada descarte tem um significado para o rastreador')
    c.no(20, 90, 300, 80, 'cinza', 'Leitura crua do VL53L0X', ['distância, sinal e status'], destaque=True)
    w, h = 215, 125
    xs = [20, 270, 520, 770]
    y1, y2 = 225, 460
    etapas = [('1. Status do chip', ['medida completa;', 'perto, só até 6 cm'], 'verm'),
              ('2. Fundo', ['peça do próprio robô', 'aprendida no dojô'], 'roxo'),
              ('3. Sinal mínimo', ['retorno mais fraco', 'que o do chão'], 'verm'),
              ('4. Confirmação', ['duas medidas na', 'mesma distância'], 'roxo'),
              ('5. Calibração', ['z = g · bruto + o', 'dois pontos'], None),
              ('6. Mediana de três', ['elimina uma', 'leitura falsa'], None),
              ('7. Dentro do dojô?', ['localização e', 'borda traseira'], 'roxo')]
    pos = [(xs[0], y1), (xs[1], y1), (xs[2], y1), (xs[3], y1), (xs[3], y2), (xs[2], y2), (xs[1], y2)]
    for (t, d, desc), (x, y) in zip(etapas, pos):
        c.no(x, y, w, h, 'azul', t, d)
        if desc:
            rot = 'nada à vista' if desc == 'verm' else 'sem informação'
            c.seta([(x + w / 2, y + h + 2), (x + w / 2, y + h + 34)], desc, tracejado=True)
            c.centro(x + w / 2, y + h + 40, rot, 16, PAL[desc][0])
    c.seta([(170, 172), (170, 223)], 'cinza')
    for i in range(3):
        c.seta([(xs[i] + w + 2, y1 + h / 2), (xs[i + 1] - 2, y1 + h / 2)], 'azul')
    c.seta([(xs[3] + w + 2, y1 + h / 2), (xs[3] + w + 24, y1 + h / 2), (xs[3] + w + 24, y2 + h / 2), (xs[3] + w + 2, y2 + h / 2)], 'azul')
    for i in (3, 2):
        c.seta([(xs[i] - 2, y2 + h / 2), (xs[i - 1] + w + 2, y2 + h / 2)], 'azul')
    c.no(20, y2, 215, h, 'lar', 'Rastreador', ['"está a z" ou', '"nada no cone"'], destaque=True)
    c.seta([(xs[1] - 2, y2 + h / 2), (237, y2 + h / 2)], 'lar')
    c.texto(20, 672, 'O que cada descarte significa para o rastreador', 19, TINTA)
    c.no(20, 710, 470, 100, 'verm', 'nada à vista',
         ['o sensor mediu e não há oponente no cone:', 'o meio do cone fica menos provável'])
    c.no(520, 710, 470, 100, 'roxo', 'sem informação',
         ['leitura não confiável (peça do robô, alvo', 'sem confirmação ou fora do dojô): mapa igual'])
    c.grava('fw_sensores')


# ============================================================ ciclo do rastreador
def ciclo():
    c = Cena()
    c.titulo(1000, 'Ciclo do rastreador bayesiano', 'Um passo a cada medida dos sensores, cerca de 20 ms, na tarefa do núcleo 0')
    w, h = 360, 150
    c.no(80, 95, w, 80, 'cinza', 'Giro do robô', ['estimado pela cinemática'], destaque=True)
    c.no(560, 95, w, 80, 'cinza', 'Leituras tratadas', ['dos sete sensores'], destaque=True)
    c.no(80, 225, w, h, 'azul', '1. Predição', ['oponente anda até 1,5 m/s', 'mapa gira junto com o robô', 'existência +0,2 % e −1 %'])
    c.no(560, 225, w, h, 'verde', '2. Correção', ['cada célula × verossimilhança', 'de cada sensor; sem leitura,', 'o meio do cone fica improvável'])
    c.no(560, 470, w, h, 'verm', '3. Restrições', ['corpo do robô e fora do dojô', 'com probabilidade zero', '0,3 % espalhado no mapa'])
    c.no(80, 470, w, h, 'lar', '4. Estimativa', ['pico e média em ±18° e ±10 cm', 'ângulo, distância e incerteza', 'visto com existência > 0,5'])
    c.no(560, 680, w, 80, 'cinza', 'Localização no dojô', ['filtro de partículas'], destaque=True)
    c.no(80, 680, w, 80, 'lar', 'Máquina de estados', ['visto, centro, caixa, confirmado'], destaque=True)
    c.seta([(260, 177), (260, 223)], 'cinza', tracejado=True)
    c.seta([(740, 177), (740, 223)], 'cinza', tracejado=True)
    c.seta([(740, 678), (740, 622)], 'cinza', tracejado=True)
    c.seta([(260, 622), (260, 678)], 'lar')
    c.seta([(442, 300), (558, 300)], TINTA)
    c.seta([(740, 377), (740, 468)], TINTA)
    c.seta([(558, 545), (442, 545)], TINTA)
    c.seta([(78, 545), (40, 545), (40, 300), (78, 300)], TINTA)
    c.centro(500, 408, 'repete a\ncada medida', 17, SUAVE)
    c.legenda(80, 790, [('cinza', 'trac', 'dado de outro módulo'), ('lar', 'linha', 'resultado para a máquina de estados')])
    c.grava('fw_rastreador_ciclo')


# ============================================================ cinemática
def cinematica():
    c = Cena()
    c.titulo(1000, 'Cinemática e acionamento das rodas', 'Do avanço e do giro solicitados pelo estado até o PWM de cada roda')
    c.grupo(0, 85, 1000, 350, 'verde', 'Comando, a cada volta do laço')
    w, h = 280, 120
    xs = [20, 360, 700]
    y1, y2 = 135, 295
    c.no(xs[0], y1, w, h, 'verde', 'Solicitação do estado', ['avanço v e giro ω'], destaque=True)
    c.no(xs[1], y1, w, h, 'verde', '1. Desaturação', ['no limite da roda, o', 'avanço cai e o giro fica'])
    c.no(xs[2], y1, w, h, 'verde', '2. Limitador', ['aceleração até 6 m/s²', 'fuga da borda sem limite'])
    c.no(xs[2], y2, w, h, 'verde', '3. Cinemática inversa', ['vE = v − ω·B/2', 'vD = v + ω·B/2'])
    c.no(xs[1], y2, w, h, 'verde', '4. Feed-forward', ['u = kS·sinal(v)', '+ kV·v + kA·a'])
    c.no(xs[0], y2, w, h, 'verm', 'PWM de cada roda', ['u ÷ tensão no motor'], destaque=True)
    c.seta([(xs[0] + w + 2, y1 + h / 2), (xs[1] - 2, y1 + h / 2)], 'verde')
    c.seta([(xs[1] + w + 2, y1 + h / 2), (xs[2] - 2, y1 + h / 2)], 'verde')
    c.seta([(xs[2] + w / 2, y1 + h + 2), (xs[2] + w / 2, y2 - 2)], 'verde')
    c.seta([(xs[2] - 2, y2 + h / 2), (xs[1] + w + 2, y2 + h / 2)], 'verde')
    c.seta([(xs[1] - 2, y2 + h / 2), (xs[0] + w + 2, y2 + h / 2)], 'verde')
    c.grupo(0, 490, 1000, 360, 'cinza', 'Acionamento e estimativa, sem encoder', lx=360)
    c.no(20, 545, 280, 95, 'verm', 'Ponte H e motores', ['HW-956 e JGB37-520'], destaque=True)
    c.seta([(160, y2 + h + 2), (160, 543)], 'verm', 'PWM de 1 kHz', rpos=(176, 450))
    c.no(360, 545, 620, 95, 'cinza', 'Modelo inverso do motor', ['atraso de 60 ms: avanço, giro e aquecimento'])
    c.seta([(302, 592), (358, 592)], 'cinza', tracejado=True)
    for x, t, d in [(360, 'Rastreador', 'gira o mapa'), (575, 'Localização', 'move as partículas'), (790, 'Limite térmico', 'acima de 60 K,|PWM a 70 %')]:
        c.no(x, 720, 190, 95, 'cinza', t, d.split('|'))
        c.seta([(x + 95, 642), (x + 95, 718)], 'cinza', tracejado=True)
    # robô diferencial, visto de cima
    CX, CY = 160, 760
    c.el.append({'type': 'rectangle', 'id': c._id(), 'x': CX - 50, 'y': CY - 45, 'width': 100, 'height': 80,
                 'roundness': {'type': 3}, 'strokeColor': TINTA, 'backgroundColor': '#495057', 'fillStyle': 'solid',
                 'strokeWidth': 2, 'roughness': 1})
    for sx in (-1, 1):
        c.el.append({'type': 'rectangle', 'id': c._id(), 'x': CX + sx * 62 - 10, 'y': CY - 18, 'width': 20, 'height': 42,
                     'roundness': {'type': 3}, 'strokeColor': '#f08c00', 'backgroundColor': '#ffec99', 'fillStyle': 'solid',
                     'strokeWidth': 2, 'roughness': 1})
    c.seta([(CX - 62, CY - 20), (CX - 62, CY - 55)], 'azul', larg=2)
    c.seta([(CX + 62, CY - 20), (CX + 62, CY - 78)], 'azul', larg=2)
    c.texto(CX - 102, CY - 52, 'vE', 18, PAL['azul'][0])
    c.texto(CX + 74, CY - 76, 'vD', 18, PAL['azul'][0])
    c.seta([(CX + 22, CY - 60), (CX, CY - 72), (CX - 22, CY - 60)], 'lar', curva=True)
    c.texto(CX - 8, CY - 100, 'ω', 20, PAL['lar'][0])
    c.seta([(CX - 62, CY + 48), (CX + 62, CY + 48)], TINTA, duas=True, larg=1)
    c.centro(CX, CY + 58, 'bitola B = 12,68 cm', 16, DETALHE)
    c.legenda(20, 880, [('verde', 'caixa', 'etapa do comando'), ('verm', 'caixa', 'potência'),
                        ('cinza', 'trac', 'estimativa sem encoder')])
    c.grava('fw_cinematica')


alimentacao()
sensores()
ciclo()
cinematica()
print('ok')
