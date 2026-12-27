"""Fixed tests on synthetic data. Generated code is never executed."""
import datetime as dt, json, math, re, statistics, hashlib, itertools
from pathlib import Path as P
cases=[]
def item(group,question,truth,mode='int'):
 suffix=dict(int='Return only the final integer.',json='Return only JSON without markdown.',raw='Return just that value. Do not include an explanation.')[mode]
 cases.append((group,question+' '+suffix,truth,mode))
item('arithmetic','A rack has 53 books. 17 are removed, 4 crates with 6 books each are added. How many books are on it?',53-17+4*6)
item('arithmetic','How many complete boxes of 13 can you fill using 275 identical jars?',275//13)
item('arithmetic','A sweater at 8500 rubles receives a discount of 20%, then the reduced price rises 15%. What is its final price in rubles?',8500*80*115//10000)
item('arithmetic','I buy 5 notebooks at 47 each and get 9 back. How much did I hand the cashier?',5*47+9)
item('arithmetic','It is 21:46 now. How many minutes remain until 01:19 tomorrow?',(24-21)*60-46+79)
item('arithmetic','An empty bus admits 19 passengers. Seven leave. Five board, then nine leave. How many passengers remain?',19-7+5-9)
item('russian','На складе 18 белых ящиков, синих в два раза больше. Треть всех ящиков увезли. Сколько ящиков осталось?',(18+36)*2//3)
item('russian','Из сообщения «Коля забрал 14 билетов, Глеб вернул 8 билетов, Вера забрала 9 билетов» выпиши имя человека, который вернул билеты.','Глеб','raw')
item('russian','В каком году закончился февраль с датой 29 февраля из вариантов 1900, 2000, 2100? Укажи только год.',2000)
item('russian','За час станок выпускает 36 деталей. Сколько получим за 2 часа 15 минут работы с постоянной скоростью?',36*135//60)
item('russian','Корабль «Восток» отправляется из Твери, а «Мир» из Брянска. Дай название города отправления «Мира» в именительном падеже.','Брянск','raw')
item('russian','В списке 51, 15, 75, 12, 45, 99, 60 сколько чисел делится одновременно на 3 и на 5?',sum(v%15==0 for v in [51,15,75,12,45,99,60]))
item('code','What integer does Python print?\nx = [3,0,8,2,7]\nprint(sum(x[1::2])+x[-1])\n',sum([3,0,8,2,7][1::2])+7)
item('code','In Python what does this expression evaluate to?\nlen(set("abracadabra") - set("cat"))\n',len(set("abracadabra")-set("cat")))
item('code','In Python what integer is printed?\nx = 2\nfor i in range(1,5):\n    x = x*2 - i\nprint(x)\n',(((2*2-1)*2-2)*2-3)*2-4)
item('code','In JavaScript what is the printed integer?\nconsole.log([1,4,2,5,7].filter(v=>v%2).reduce((a,v)=>a+v*2,0));\n',sum(2*v for v in [1,4,2,5,7]if v%2))
item('code','Table t(x) contains integer rows 2, 2, NULL, 5, NULL, 7. What integer is returned by SELECT COUNT(DISTINCT x) FROM t?',3)
item('code','In Python what exact string is printed, without the newline?\ns = "abXYcd"\nprint(s[1:5][::-1])\n','abXYcd'[1:5][::-1],'raw')
item('data','Order these labels by ascending integer suffix. Give a JSON array of strings. Labels are R52, A4, Z30, D9.',sorted(['R52','A4','Z30','D9'],key=lambda t:int(t[1:])),'json')
item('data','Read: Ada=7, Bao=4, Cora=9, Dora=3. Give the names whose values exceed 4 as a JSON array ordered by descending value.',['Cora','Ada'],'json')
item('data','Code DB8 is closed, code LD3 is open with 16 seats and code LD8 is open with 9 seats. Report the open code with fewer seats as a JSON object with fields code and seats. Seats must be an integer.',{'code':'LD8','seats':9},'json')
item('data','Give the date exactly 26 days after 2024-02-11 in ISO YYYY-MM-DD format.',str(dt.date(2024,2,11)+dt.timedelta(days=26)),'raw')
item('data','Record C03 = AA20. Record B29 = ME08. Correction: change C03 to TT42. What is the current value of record C03?','TT42','raw')
item('data','Give sorted unique integers that appear in both lists as a JSON array. First list [8,4,8,7,9,20], second list [2,8,20,20,6,9].',sorted(set([8,4,8,7,9,20])&set([2,8,20,20,6,9])),'json')
assert len(cases)==24
def prompts():
 return {'spot_%02d'%i:p for i,(_,p,_,_)in enumerate(cases,1)}
def semantic_equal(a,b):
 if type(a)!=type(b):return False
 if type(b) is dict:return a.keys()==b.keys() and all(semantic_equal(a[k],b[k])for k in a)
 if type(b) is list:return len(a)==len(b) and all(semantic_equal(u,v)for u,v in zip(a,b))
 return a==b
def pairs(items):
 out=dict(items)
 if len(out)!=len(items):raise ValueError()
 return out
def grade(task,row):
 idx=int(task.split('_')[-1])-1
 assert 0<=idx<len(cases)
 group,prompt,target,mode=cases[idx]
 result=row['output'].strip()
 ok=False
 if row.get('done') and not row.get('error') and not row.get('calls') and not row.get('finish')=='length':
  if mode=='json':
   try:ok=semantic_equal(json.loads(result,object_pairs_hook=pairs),target)
   except (ValueError,TypeError,RecursionError):pass
  else:ok=result==str(target)
 row.update(valid=ok,group=group,benchmark='fixed24-v1',expected=target,format=mode)
 if mode=='int':
  # Auxiliary metric only for explicit arithmetic, never replace exact scoring.
  last=re.search(r'(?:^|=\s*)(-?\d+)\.?$',result)
  row['explicit_final_number']=bool(last and last[1]==str(target))
 return row
if __name__=='__main__':
 assert len(set(prompts().values()))==24
 for i,(category,prompt,answer,fmt)in enumerate(cases,1):
  a=json.dumps(answer,ensure_ascii=False) if fmt=='json' else str(answer)
  for s,should in ((a,True),('extra '+a,False),('',False)):
   assert grade('spot_%02d'%i,{'output':s,'done':True})['valid']==should
 assert not semantic_equal(True,1)
 assert not grade('spot_21',{'output':'{"code":"abc","code":"LD8","seats":9}','done':True})['valid']
 assert not grade('spot_01',{'output':'60','done':True,'finish':'length'})['valid']
 print('24 positive 51 negative checks passed',hashlib.sha256(json.dumps(cases,ensure_ascii=False).encode()).hexdigest()[:14])
