"""Prepare reviewable edits, accepting only exact matches and fully known names."""
import collections
import json
import re
import sys
from pathlib import Path
from audit import OUT, CN, compatible, save
import hud

BASE = Path(__file__).resolve().parent

def load_terms():
    result = {}
    for path in sorted(BASE.glob('*.tsv')):
        for line in path.read_text(encoding='utf-8').splitlines():
            if not line or line.startswith('#'):
                continue
            a, b = line.split('\t', 1)
            result[a.replace('\\r', '\r').replace('\\n', '\n').replace('\\t', '\t').casefold()] = b if a.startswith('$') else b.replace('\\r', '\r').replace('\\n', '\n').replace('\\t', '\t')
    return result

def main():
    audit = json.loads((OUT / 'audit.json').read_text(encoding='utf-8'))
    terms = load_terms()
    phrase = re.compile(r"(?<![A-Za-z])(?:" + '|'.join(re.escape(x) for x in sorted(terms, key=len, reverse=True)) + r")(?![A-Za-z])", re.I)
    allowed = {'witchy','coco','lux','fc','bdor','mbo','smp','kda','fq','wp','mlb','ks','bbb','doaxvv','hg','hv','bdo','sg','hh','cbbe','3ba','bhunp','uunp','tbd','v1','v2','v3','on','off','prufei'}
    def compose(text):
        if len(text) > 150 or '<' in text or '\n' in text:
            return None
        # Reorder two common name constructions before translating their components.
        text = re.sub(r'(.+) in a Jar$', r'瓶装\1', text)
        text = phrase.sub(lambda m: terms[m[0].casefold()], text)
        match = re.fullmatch(r'(.+) of (?:the )?(.+)', text, re.I)
        if match:
            text = match[2] + '之' + match[1]
        text = phrase.sub(lambda m: terms[m[0].casefold()], text)
        rest = re.findall(r"[A-Za-z]+(?:'[A-Za-z]+)?", text)
        if any(len(w) > 1 and w.casefold() not in allowed and not re.fullmatch('[IVX]+', w) for w in rest):
            return None
        if not CN.search(text):
            return None
        text = re.sub(r'(?<=[\u3400-\u9fff]) +(?=[\u3400-\u9fff])', '', text)
        return text
    planned = []
    remaining = []
    for row in audit['candidates']:
        if row['localized']:
            remaining.append(row)
            continue
        source = row['source']
        target = row['suggested'] or terms.get(source.casefold())
        books = {('Hothtrooper44_ArmorCompilation.esp', '0200183C', 'DESC'): 'ulag.txt',
                 ('Hothtrooper44_ArmorCompilation.esp', '02021F9F', 'DESC'): 'ritual.txt'}
        book = books.get((row['plugin'], row['form'], row['field']))
        if book:
            target = (BASE / 'books' / book).read_text(encoding='utf-8').replace('\n', '\r\n')
        if not target and row['plugin'] == 'Hothtrooper44_ArmorCompilation.esp':
            suffix = '\r\n\r\nChoose the settings for this Armor\r\n\r\nClick a setting to change it'
            if source.endswith(suffix):
                title = compose(re.sub(' +', ' ', source[:-len(suffix)]))
                if title:
                    target = title + '\r\n\r\n选择此护甲的设置\r\n\r\n点击选项进行更改'
            m = re.fullmatch(r'Can Temper Auxiliary (.+) Armor and Weapons twice as well\.', source)
            if m and (material := compose(m[1])):
                target = f'附加{material}护甲与武器的强化效果翻倍。'
            distribution = {'AFFLICTED': ('灾民', '护甲'), 'ALIKR': ('阿利克尔战士', '红卫骑士锁甲'),
                            'BANDIT': ('强盗', '护甲'), 'BATTLEMAGE': ('战斗法师决斗者', '护甲'),
                            'CREATURES': ('生物', '沉浸式装甲部件'), 'DRAUGR': ('尸鬼', '盾牌'),
                            'FORSWORN': ('弃誓者', '护甲'), 'HUNTER': ('猎人', '护甲'),
                            'KHAJIIT': ('卡吉特商人', '护甲'), 'ORC': ('要塞兽人', '护甲'),
                            'ROBBER': ('遭遇的劫匪与盗贼', '护甲'), 'SAILOR': ('水手与海盗', '护甲'),
                            'SOLDIER': ('士兵', '护甲'), 'THALMOR': ('梭默', '冰川水晶与瓦登费尔玻璃护甲'),
                            'VAMPIRE': ('吸血鬼', '护甲'), 'VIGILANT': ('斯坦达尔警戒者', '护甲'),
                            'WARLOCK': ('术士、死灵法师及学院之外的法师', '护甲')}
            title = source.split('\r\n', 1)[0].removesuffix(' DISTRIBUTION')
            if title in distribution and 'Controls the Specific Distribution' in source and source.endswith('Click a setting to change it'):
                who, what = distribution[title]
                target = f'{who}装备分发\r\n\r\n设置向{who}分发{what}的规则。\r\n\r\n点击选项进行更改。'
        method = 'exact'
        if not target and not row['internal'] and row['field'] in ('FULL', 'SHRT') and row['sig'] in ('ARMO','WEAP','AMMO','MISC','ACTI','CONT','TREE','FLOR','ENCH','SPEL','MGEF','RACE','PERK'):
            target = compose(source)
            method = 'composed-name'
        if target and compatible(source, target):
            if method == 'composed-name':
                assert re.findall(r'\d+(?:\.\d+)?', source) == re.findall(r'\d+(?:\.\d+)?', target)
            planned.append(dict(row, target=target, method=method))
        else:
            remaining.append(row)
    ui = []
    ui_remaining = []
    for row in audit['ui']:
        source = row['source']
        target = terms.get(row['key'].casefold()) or terms.get(source.casefold()) or row['suggested']
        if not target and row['path'].endswith('/truehud_english.txt'):
            target = hud.translate(source)
        if target and compatible(source, target):
            ui.append(dict(row, target=target))
        else:
            ui_remaining.append(row)
    save('plan.json', dict(plugins=planned, ui=ui))
    save('remaining.json', dict(plugins=remaining, ui=ui_remaining))
    print(json.dumps(dict(plugin_fields=len(planned), plugins=len(set(r['plugin'] for r in planned)),
                         composed=sum(r['method']=='composed-name' for r in planned), ui_fields=len(ui),
                         ui_files=len(set(r['path'] for r in ui)), remaining=len(remaining), ui_remaining=len(ui_remaining),
                         top_remaining=collections.Counter(r['plugin'] for r in remaining if not r['internal']).most_common(15)), ensure_ascii=False, indent=2))

if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    main()
