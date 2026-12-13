"""Offline: join original Sudoku external class relocations to 1A543a dylib extdefs."""
import argparse
import hashlib
from pathlib import Path
import struct


def tables(path, digest, filetype):
    raw=path.read_bytes()
    assert hashlib.sha256(raw).hexdigest()==digest, path
    magic,cpu,sub,kind,count=struct.unpack_from('<5I',raw)
    assert (magic,cpu,sub,kind)==(0xfeedface,12,6,filetype)
    def fields(fmt,pos): return struct.unpack_from('<'+fmt,raw,pos)
    pos=28; loads=[]; ids=[]
    for _ in range(count):
        cmd,size=fields('2I',pos)
        if cmd in (12,13):
            name,stamp,current,compat=fields('4I',pos+8)
            (ids if cmd==13 else loads).append((raw[pos+name:pos+size].split(b'\0')[0].decode(),stamp,current,compat))
        elif cmd==2:
            sym,nsyms,strings,strsize=fields('4I',pos+8)
        elif cmd==11:
            first,number,undef,nundef=fields('4I',pos+16)
            rel,nrel=fields('2I',pos+64)
        pos+=size
    def nlist(i):
        assert i<nsyms
        off,flags,sect,desc,value=fields('IBBHI',sym+12*i)
        name=raw[strings+off:raw.index(b'\0',strings+off,strings+strsize)].decode('ascii')
        return name,(flags,sect,desc,value)
    ext={}
    for i in range(first,first+number):
        name,entry=nlist(i)
        if name.startswith('.objc_class_name_') or name in ('_NSProtocolFromString','_class_conformsToProtocol','_objc_getProtocol',
                                                            '___udivsi3','___divsi3','___umodsi3','___modsi3',
                                                            '___addsf3','___subsf3','___divsf3'):
            assert name not in ext
            ext[name]=(i,entry)
    refs=[]
    if filetype==2:
        for i in range(nrel):
            va,word=fields('2I',rel+8*i)
            idx=word&0xffffff
            assert word>>24==12 and undef<=idx<undef+nundef
            name,(flags,sect,desc,val)=nlist(idx)
            if name.startswith('.objc_class_name_'):
                assert (flags,sect,val)==(1,0,0) and 1<=desc>>8<=len(loads)
                refs.append((va,idx,name,loads[(desc>>8)-1]))
    return ids,ext,refs


def class_record(path, target):
    """Read fragile metadata from the already digest-checked owner (never loaded)."""
    raw=path.read_bytes(); off=28; sections=[]
    def words(pos,n): return struct.unpack_from(f'<{n}I',raw,pos)
    for _ in range(words(16,1)[0]):
        cmd,size=words(off,2)
        if cmd==1:
            for i in range(words(off+48,1)[0]):
                s=off+56+68*i; va,length,file=words(s+32,3)
                sections.append((va,length,file,raw[s:s+16].rstrip(b'\0'),raw[s+16:s+32].rstrip(b'\0')))
        off+=size
    def locate(ptr): return next(file+ptr-va for va,n,file,_,_ in sections if va<=ptr<va+n)
    def name(ptr):
        start=locate(ptr); return raw[start:raw.index(0,start)].decode('ascii')
    [(start,n,file,_,_)]=[s for s in sections if s[3:]==(b'__class',b'__OBJC')]
    cls,=[words(p,12) for p in range(file,file+n,48) if name(words(p+8,1)[0])==target]
    fields={}; sends={}; meta=words(locate(cls[0]),12)
    if cls[6]:
        ivars=locate(cls[6])
        for i in range(words(ivars,1)[0]):
            key,type_,offset=words(ivars+4+i*12,3); fields[name(key)]=(offset,name(type_))
    for sign,rec in [('-',cls),('+',meta)]:
        if not rec[7]: continue
        methods=locate(rec[7])
        for i in range(words(methods+4,1)[0]):
            key,type_,imp=words(methods+8+i*12,3); sends[sign+name(key)]=(name(type_),imp)
    return name(cls[1]) if cls[1] else None,cls[5],fields,sends


def animation_layout(path):
    parent,size,fields,sends=class_record(path,'UIAnimator')
    assert (parent,size)==('NSObject',32)
    assert [fields[k][0] for k in ('_animations','_lastUpdateTime','_lcdHeartbeat','_tvHeartbeat','_lcdCount','_tvCount')]==[4,8,16,20,24,28]
    assert sends['-addAnimation:withDuration:start:']==('v24@0:4@8d12c20',0x323fbd08)
    assert sends['-startAnimation:']==('v12@0:4@8',0x323fc008)
    assert sends['-stopAnimation:']==('v12@0:4@8',0x323fc04c)
    assert sends['-fractionForAnimation:']==('f12@0:4@8',0x323fc270)
    parent,size,fields,sends=class_record(path,'UIAnimation')
    assert [fields[k][0] for k in ('_startTime','_duration','_state')]==[20,28,36]
    assert (parent,size,fields['_target'])==('NSObject',40,(4,'@'))
    assert sends['-initWithTarget:'][0]=='@12@0:4@8' and sends['-target'][0]=='@8@0:4'
    parent,size,fields,sends=class_record(path,'UITransformAnimation')
    assert (parent,size)==('UIAnimation',88)
    for name,offset in [('Start',40),('End',64)]:
        assert fields['_'+name.lower()+'Transform'][0]==offset
        assert sends['-set'+name+'Transform:'][0]=='v32@0:4{CGAffineTransform=ffffff}8'


def text_view_layout(path):
    parent,size,fields,sends=class_record(path,'UIScroller')
    assert (parent,size)==('UIView',328)
    assert fields['_delegate']==(36,'@')
    assert sends['-setDelegate:']==('v12@0:4@8',0x323ca93c)
    assert sends['-delegate']==('@8@0:4',0x323ca9e0)
    assert [fields[k][0] for k in ('_scrollerFlags','_leftRubberBandWidth','_rightRubberBandWidth',
        '_topRubberBandHeight','_bottomRubberBandHeight','_bottomBufferHeight')]==[48,80,84,88,92,96]
    assert sends['-setAllowsRubberBanding:']==('v12@0:4c8',0x323ca0e0)
    assert sends['-displayScrollerIndicators']==('v8@0:4',0x323ca4f0)
    assert sends['-setShowScrollerIndicators:']==('v12@0:4c8',0x323ca1f0)
    assert sends['-_hideScrollIndicators']==('v8@0:4',0x323ca450)
    assert sends['-setRubberBand:forEdges:']==('v16@0:4f8i12',0x323ca670)
    assert sends['-setFrame:']==('v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x323c998c)
    parent,size,fields,sends=class_record(path,'UITextView')
    assert (parent,size)==('UIScroller',404)
    assert fields['m_textColor']==(356,'^{CGColor=}')
    assert sends['-textColor']==('^{CGColor=}8@0:4',0x3242d440)
    assert sends['-setTextColor:']==('v12@0:4^{CGColor=}8',0x3242d3e4)
    assert [fields['m_'+key][0] for key in ('webView','textFont','textSize','marginTop','editable','scrollOnMouseUp')]==[
        328,344,348,352,400,401]
    for key,signature,imp in [('initWithFrame:','@24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x3242c490),
                              ('commonInit','v8@0:4',0x3242c840),('setText:','v12@0:4@8',0x3242d008),
                              ('text','@8@0:4',0x3242f024),('setTextFont:','v12@0:4@8',0x3242d31c),
                              ('setTextSize:','v12@0:4f8',0x3242d39c),('textSize','f8@0:4',0x3242d394),
                              ('setEditable:','v12@0:4c8',0x3242d454),('isEditable','c8@0:4',0x3242d448)]:
        assert sends['-'+key]==(signature,imp),key


def alert_layout(path):
    parent,size,fields,sends=class_record(path,'UIPushButton')
    assert (parent,size,fields['_title'])==('UIControl',84,(52,'@"NSString"'))
    assert sends['-title']==('@8@0:4',0x323f0958)
    assert sends['-setTitle:']==('v12@0:4@8',0x323f08dc)
    assert sends['-dealloc']==('v8@0:4',0x323f0660)
    inherited={'-title','-setTitle:','-dealloc'}
    parent,size,fields,sends=class_record(path,'UIThreePartButton')
    rect='{CGRect="origin"{CGPoint="x"f"y"f}"size"{CGSize="width"f"height"f}}'
    slices='{?="left"'+rect+'"middle"'+rect+'"right"'+rect+'}'
    assert (parent,size,fields)==('UIPushButton',132,{'_bkgndSlices':(84,slices)})
    assert inherited.isdisjoint(sends)
    parent,size,fields,sends=class_record(path,'UINavBarButton')
    assert (parent,size)==('UIThreePartButton',148)
    assert fields=={'_style':(132,'i'),'_barStyle':(136,'i'),'_padding':(140,'f'),'_multiple':(144,'c')}
    assert inherited.isdisjoint(sends)
    assert sends['-setNavBarButtonStyle:']==('v12@0:4i8',0x323d5e28)
    parent,size,fields,sends=class_record(path,'UIAlertSheet')
    assert parent=='UIView' and size==96
    assert [fields[k] for k in ('_delegate','_titleLabel','_bodyTextLabel','_context','_defaultButton','_buttons')]==[
        (28,'@'),(32,'@"UITextLabel"'),(36,'@"UITextLabel"'),(44,'@'),(48,'@"UIPushButton"'),(72,'@"NSMutableArray"')]
    for key,type_,imp in [('initWithTitle:buttons:defaultButtonIndex:delegate:context:','@28@0:4@8@12i16@20@24',0x3241236c),
                          ('presentSheetFromAboveView:','v12@0:4@8',0x32414e18),('setTitle:','v12@0:4@8',0x32412abc),
                          ('setDelegate:','v12@0:4@8',0x32413420),('delegate','@8@0:4',0x324134c4),
                          ('addButtonWithTitle:','@12@0:4@8',0x324133a8),
                          ('setBodyText:','v12@0:4@8',0x32412b34),('buttonCount','i8@0:4',0x32413400),
                          ('popupAlertAnimated:','v12@0:4c8',0x32414dd0),('dismiss','v8@0:4',0x32414e38),
                          ('_buttonClicked:','v12@0:4@8',0x3241351c)]:
        assert sends['-'+key]==(type_,imp),key


def protocol_and_number(directory):
    objc=directory/'libobjc.A.dylib'; foundation=directory/'Foundation'
    assert class_record(objc,'Object')[:3]==(None,4,{'isa':(0,'#')})
    parent,size,fields,sends=class_record(objc,'Protocol'); assert (parent,size)==('Object',20)
    assert fields['protocol_name']==(4,'*') and {k:v[0] for k,v in fields.items()}=={
        'protocol_name':4,'protocol_list':8,'instance_methods':12,'class_methods':16}
    for key,want in [('-name','r*8@0:4'),('-conformsTo:','c12@0:4@8'),('-isEqual:','c12@0:4@8'),
                     ('-descriptionForInstanceMethod:','^{objc_method_description=:*}12@0:4:8'),
                     ('-descriptionForClassMethod:','^{objc_method_description=:*}12@0:4:8')]:
        assert sends[key][0]==want,key
    for target,parent in [('NSValue','NSObject'),('NSNumber','NSValue'),('NSCFNumber','NSNumber')]:
        actual,size,fields,sends=class_record(foundation,target)
        assert (actual,size,fields)==(parent,4,{})
        if target=='NSNumber':
            assert sends['+numberWithInt:'][0]=='@12@0:4i8' and sends['+numberWithFloat:'][0]=='@12@0:4f8'
        if target=='NSCFNumber':
            assert sends['-intValue'][0]=='i8@0:4' and sends['-floatValue'][0]=='f8@0:4'


def file_classes(directory):
    for cls,parent,size,methods in [
            ('NSBundle','NSObject',36,{'+mainBundle':'@8@0:4','-bundlePath':'@8@0:4','-pathForResource:ofType:':'@16@0:4@8@12'}),
            ('NSFileManager','NSObject',4,{'+defaultManager':'@8@0:4','-fileExistsAtPath:':'c12@0:4@8','-enumeratorAtPath:':'@12@0:4@8',
                                          '-isReadableFileAtPath:':'c12@0:4@8',
                                          '-createFileAtPath:contents:attributes:':'c20@0:4@8@12@16'}),
            ('NSPropertyListSerialization','NSObject',28,{'+dataFromPropertyList:format:errorDescription:':'@20@0:4@8I12^@16'}),
            ('NSEnumerator','NSObject',4,{}),('NSDirectoryEnumerator','NSEnumerator',4,{'-nextObject':'@8@0:4'}),
            ('NSString','NSObject',4,{'-rangeOfCharacterFromSet:':'{_NSRange=II}12@0:4@8',
                                      '-isEqualToString:':'c12@0:4@8',
                                      '-componentsSeparatedByString:':'@12@0:4@8'}),
            ('NSCharacterSet','NSObject',4,{'+decimalDigitCharacterSet':'@8@0:4','+punctuationCharacterSet':'@8@0:4',
                                           '-characterIsMember:':'c12@0:4S8','-longCharacterIsMember:':'c12@0:4L8'}),
            ('NSDictionary','NSObject',4,{}),('NSMutableDictionary','NSDictionary',4,{}),
            ('NSCoder','NSObject',4,{}),('NSKeyedArchiver','NSCoder',72,{'+archiveRootObject:toFile:':'c16@0:4@8@12'}),
            ('NSKeyedUnarchiver','NSCoder',72,{'+unarchiveObjectWithFile:':'@12@0:4@8'})]:
        dylib='CoreFoundation' if cls in ('NSDictionary','NSMutableDictionary') else 'Foundation'
        sup,n,_,sends=class_record(directory/dylib,cls)
        assert (sup,n)==(parent,size),cls
        for sel,t in methods.items(): assert sends[sel][0]==t,(cls,sel)


def celestial_layout(path):
    [identity],ext,_=tables(path,'62776431b40b73f006086b8ffb739c78775d39436be9afa28dc2e0fa3e8134db',6)
    # This firmware predates Chess's LC_LOAD_DYLIB timestamp (1192063670).
    assert identity==('/System/Library/Frameworks/Celestial.framework/Celestial',1180212755,1<<16,1<<16)
    assert ext['.objc_class_name_AVQueue']==(2595,(3,0,0,0))
    parent,size,fields,sends=class_record(path,'AVQueue')
    assert (parent,size)==('NSObject',20)
    assert fields=={'_mutex':(4,'@"NSRecursiveLock"'),'_items':(8,'@"NSMutableArray"'),
                    '_reserved':(12,'^v'),'_flags':(16,'I')}
    for sel,encoding in {'+avQueue':'@8@0:4','-init':'@8@0:4','-itemCount':'I8@0:4',
                         '-itemAtIndex:':'@12@0:4I8','-indexOfItem:':'I12@0:4@8','-itemAfterItem:':'@12@0:4@8',
                         '-appendItem:error:':'c16@0:4@8^@12','-removeItem:':'c12@0:4@8',
                         '-removeItemAtIndex:':'c12@0:4I8','-removeAllItems':'v8@0:4'}.items():
        assert sends[sel][0]==encoding,sel
    assert ext['.objc_class_name_AVItem']==(2568,(3,0,0,0))
    parent,size,fields,sends=class_record(path,'AVItem')
    assert (parent,size)==('NSObject',8)
    assert fields=={'_priv':(4,'^{AVItemPrivate=@@"NSString"dfffIcc@"NSDictionary"iqq}')}
    for sel,encoding in {'+avItem':'@8@0:4','+avItemWithPath:error:':'@16@0:4@8^@12',
                         '-init':'@8@0:4','-dealloc':'v8@0:4','-initWithError:':'@12@0:4^@8',
                         '-initWithPath:error:':'@16@0:4@8^@12','-setPath:error:':'c16@0:4@8^@12',
                         '-path':'@8@0:4','-volume':'f8@0:4','-setVolume:':'v12@0:4f8'}.items():
        assert sends[sel][0]==encoding,sel
    assert ext['.objc_class_name_AVController']==(2536,(3,0,0,0))
    parent,size,fields,sends=class_record(path,'AVController')
    assert (parent,size)==('NSObject',8)
    assert list(fields)==['_priv'] and fields['_priv'][0]==4 and fields['_priv'][1].startswith('^{AVControllerPrivate=')
    for sel,encoding in {'-init':'@8@0:4','-dealloc':'v8@0:4','-delegate':'@8@0:4','-setDelegate:':'v12@0:4@8',
                         '-currentItem':'@8@0:4','-setCurrentItem:':'v12@0:4@8','-currentTime':'d8@0:4',
                         '-setCurrentTime:':'v16@0:4d8','-play:':'c12@0:4^@8','-pause':'v8@0:4'}.items():
        assert sends[sel][0]==encoding,sel


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('sudoku',type=Path)
    p.add_argument('owner_directory',type=Path,help='UIKit, Foundation, CoreFoundation and libobjc.A.dylib')
    p.add_argument('--celestial',type=Path,help='also check AVQueue, AVItem and AVController against the original 1A543a Celestial dylib')
    a=p.parse_args()
    if a.celestial: celestial_layout(a.celestial)
    _,_,refs=tables(a.sudoku,'1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c',2)
    owners={}
    for lib,digest in (
            ('UIKit','83ef92748156d37ba344373b86c80b735d4473d4dc90cff38bf0b8beebb214a3'),
            ('Foundation','572af84d8c66991aa87083eb4d20cfa2fe94d755113a2baf2f01434f0681ac98'),
            ('CoreFoundation','4d8b048ae4a27763169213484ae3186fa293436d9f92deba1f177f256b0ae73c'),
            ('libobjc.A.dylib','a02e83d24ac4ecea35ff0d94df60647c3b33b8c8c48ade9df3c2581cd28db98d')):
        [identity],ext,_=tables(a.owner_directory/lib,digest,6)
        assert Path(identity[0]).name==lib
        if lib=='libobjc.A.dylib':
            assert ext['_class_conformsToProtocol']==(612,(15,1,0,0x30e941c8)) and '_objc_getProtocol' not in ext
        if lib=='Foundation':
            assert ext['.objc_class_name_NSProcessInfo'][1]==(3,0,0,0)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'NSProcessInfo')
            assert (parent,size,fields['arguments'])==('NSObject',24,(8,'@"NSArray"'))
            assert sends['+processInfo'][0]==sends['-arguments'][0]=='@8@0:4'
            assert ext['_NSProtocolFromString']==(5199,(15,1,8,0x308ba6ac))
            assert ext['.objc_class_name_NSCharacterSet']==(5411,(3,0,0,0))
            for name,index in [('NSData',5250),('NSFileHandle',5259)]:
                assert ext['.objc_class_name_'+name]==(index,(3,0,0,0))
                parent,size,fields,sends=class_record(a.owner_directory/lib,name)
                assert (parent,size,fields)==('NSObject',4,{})
                if name=='NSData':
                    assert sends['+dataWithBytes:length:'][0]=='@16@0:4r^v8I12'
                    assert sends['-bytes'][0]=='r^v8@0:4'
                else:
                    assert sends['+fileHandleForReadingAtPath:'][0]=='@12@0:4@8'
                    assert sends['-readDataOfLength:'][0]=='@12@0:4I8'
            assert ext['.objc_class_name_NSThread']==(5398,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'NSThread')
            assert (parent,size)==('NSObject',52)
            assert fields=={'_private':(4,'@'),'_bytes':(8,'[44C]')}
            assert sends['+detachNewThreadSelector:toTarget:withObject:'][0]=='v20@0:4:8@12@16'
            for key in ('+currentThread','+mainThread'):
                assert sends[key][0]=='@8@0:4',key
            for key in ('+isMultiThreaded','+isMainThread','-isMainThread','-isExecuting','-isFinished'):
                assert sends[key][0]=='c8@0:4',key
        if lib=='UIKit':
            assert '.objc_class_name_NSThread' not in ext
            assert class_record(a.owner_directory/lib,'UIApplication')[3]['-userLibraryDirectory'][0]=='@8@0:4'
            assert ext['.objc_class_name_UITransitionView']==(6223,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITransitionView')
            assert (parent,size,fields['_delegate'])==('UIView',48,(40,'@'))
            assert sends['-delegate'][0]=='@8@0:4' and sends['-setDelegate:'][0]=='v12@0:4@8'
            assert sends['-transition:toView:'][0]=='c16@0:4i8@12'
            assert ext['.objc_class_name_UINavigationItem']==(6196,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UINavigationItem')
            assert (parent,size,fields['_title'])==('NSObject',28,(4,'@"NSString"'))
            assert sends['-title'][0]=='@8@0:4' and sends['-setTitle:'][0]=='v12@0:4@8'
            assert sends['-initWithTitle:'][0]=='@12@0:4@8'
            sends=class_record(a.owner_directory/lib,'UINavigationBar')[3]
            assert sends['-pushNavigationItem:'][0]=='v12@0:4@8' and sends['-topItem'][0]=='@8@0:4'
            assert sends['-popNavigationItem'][0]==sends['-hideButtons'][0]=='v8@0:4'
            assert ext['.objc_class_name_UITable']==(6204,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITable')
            assert (parent,size)==('UIScroller',424)
            assert [fields[k][0] for k in ('_dataSource','_tableColumns','_visibleCells','_selectedRow','_rowCount')]==[328,332,360,368,376]
            assert sends['-initWithFrame:'][0]=='@24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8'
            assert sends['-addTableColumn:'][0]==sends['-setDelegate:'][0]==sends['-setDataSource:'][0]=='v12@0:4@8'
            assert sends['-dataSource'][0]==sends['-tableColumns'][0]=='@8@0:4'
            assert sends['-numberOfRows'][0]==sends['-selectedRow'][0]=='i8@0:4'
            assert sends['-reloadData'][0]=='v8@0:4'
            assert ext['.objc_class_name_UITableColumn']==(6211,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITableColumn')
            assert (parent,size)==('NSObject',16)
            assert fields=={'_identifier':(4,'@"NSString"'),'_title':(8,'@"NSString"'),'_width':(12,'f')}
            assert sends['-initWithTitle:identifier:width:'][0]=='@20@0:4@8@12f16'
            assert sends['-title'][0]==sends['-identifier'][0]=='@8@0:4'
            assert sends['-width'][0]=='f8@0:4'
            assert ext['.objc_class_name_UITableCell']==(6214,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITableCell')
            assert (parent,size)==('UIView',44)
            assert [fields[k][0] for k in ('_transientData','_rightMargin','_tableCellFlags','_disclosureView')]==[28,32,36,40]
            assert '-init' not in sends
            assert ext['.objc_class_name_UISimpleTableCell']==(6222,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UISimpleTableCell')
            assert (parent,size)==('UITableCell',64)
            assert fields=={'_font':(44,'^{__GSFont=}'),'_iconImageView':(48,'@"UIImageView"'),
                            '_indentationLevel':(52,'I'),'_title':(56,'@"NSString"'),'_titleColor':(60,'i')}
            assert '-init' not in sends
            assert sends['-setTitle:'][0]=='v12@0:4@8' and sends['-title'][0]=='@8@0:4'
            for name,index in [('UIPushButton',6233),('UIThreePartButton',6296),('UINavBarButton',6193)]:
                assert ext['.objc_class_name_'+name]==(index,(3,0,0,0))
            for name in ('UIAnimator','UIAnimation','UITransformAnimation','UIKeyboardImpl','UIKeyboard','UITextLoupe','UIScroller','UITextView',
                         'UIControl','UIImageView','UIImage','UIProgressIndicator'):
                assert ext['.objc_class_name_'+name][1]==(3,0,0,0)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIProgressIndicator')
            assert (parent,size)==('UIView',36)
            assert fields=={'_duration':(28,'f'),'_progressIndicatorFlags':(32,'{?="style"b3"animating"b1"reserved"b28}')}
            assert sends['+size']==('{CGSize=ff}8@0:4',0x3240dabc)
            assert sends['+defaultSizeForStyle:']==('{CGSize=ff}12@0:4i8',0x3240da88)
            assert sends['-setStyle:']==('v12@0:4i8',0x3240daf8)
            assert sends['-startAnimation']==('v8@0:4',0x3240dba8)
            assert sends['-stopAnimation']==('v8@0:4',0x3240dd14)
            assert sends['-setAnimationDuration:']==('v12@0:4f8',0x3240dd54)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIControl')
            assert (parent,size)==('UIView',52)
            assert [fields[k][0] for k in ('_targetActions','_previousPoint','_downTime','_controlFlags')]==[28,32,40,48]
            assert sends['-shouldTrack']==('c8@0:4',0x323ef0fc)
            assert sends['-setHighlighted:']==('v12@0:4c8',0x323ef044)
            assert sends['-setRequiresDisplayOnTracking:']==('v12@0:4c8',0x323ef02c)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIImageView')
            assert (parent,size,fields)==('UIControl',52,{})
            assert sends['-initWithImage:']==('@12@0:4@8',0x3240d500)
            assert sends['-setImage:']==('v12@0:4@8',0x3240d580)
            assert sends['-shouldTrack']==('c8@0:4',0x3240d5c0)
            assert sends['-imageRef']==('^{CGImage=}8@0:4',0x3240d650)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIImage')
            assert (parent,size)==('NSObject',12)
            assert fields['_imageRef']==(4,'^v') and fields['_imageFlags'][0]==8
            assert sends['+applicationImageNamed:']==('@12@0:4@8',0x323bbdbc)
            assert sends['-initWithContentsOfFile:']==('@12@0:4@8',0x323bbe74)
            assert sends['-imageRef']==('^{CGImage=}8@0:4',0x323bc0c0)
            assert sends['-coreSurfaceBuffer']==('^{__CoreSurfaceBuffer=}8@0:4',0x323bc0d4)
            assert sends['-size']==('{CGSize=ff}8@0:4',0x323bd2b8)
            assert sends['-dealloc']==('v8@0:4',0x323bc04c)
            animation_layout(a.owner_directory/lib)
            text_view_layout(a.owner_directory/lib)
            assert ext['.objc_class_name_UITextField']==(6237,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITextField')
            assert (parent,size)==('UIControl',204)
            assert fields['_text']==(80,'@"NSString"')
            assert fields['_textFieldFlags']==(124,'{?="borderStyle"b2"isEditing"b1"secureTextChanged"b1"guard"b1'
                '"delegateRespondsToHandleKeyDown"b1"autosizeTextToFit"b1"verticallyCenterText"b1'
                '"horizontallyCenterText"b1"isAnimating"b4"inactiveHasDimAppearance"b1}')
            assert fields['_delegate']==(136,'@')
            assert sends['-initWithFrame:']==('@24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x323f27d0)
            assert sends['-setBorderStyle:']==('v12@0:4i8',0x323f388c)
            assert sends['-setText:']==('v12@0:4@8',0x323f2f90)
            assert sends['-text']==('@8@0:4',0x323f2920)
            assert sends['-delegate']==('@8@0:4',0x323f4460)
            assert sends['-setDelegate:']==('v12@0:4@8',0x323f4458)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UITextLoupe')
            assert (parent,size)==('UIView',300)
            assert [fields['m_'+key][0] for key in ('webView','points','index','yOffset','firstUpdate','topConstrained')]==[
                28,32,288,292,296,297]
            for key,signature,imp in [('initWithFrame:','@24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x3249635c),
                                      ('setWebView:','v12@0:4@8',0x32496520),('setTopConstrained:','v12@0:4c8',0x32496580),
                                      ('clearPoints','v8@0:4',0x32496e10),
                                      ('drawRect:','v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x32496e5c)]:
                assert sends['-'+key]==(signature,imp),key
            assert ext['.objc_class_name_UIView']==(6167,(3,0,0,0))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIView')
            assert (parent,size,fields['_tapInfo'])==('UIResponder',28,(8,'@"UIViewTapInfo"'))
            assert [fields[k][0] for k in ('_layer','_gestureInfo','_charge','_tag','_viewFlags')]==[4,12,16,20,24]
            assert sends['-init'][0]=='@8@0:4'
            assert sends['-setTapDelegate:']==('v12@0:4@8',0x323c3ee4)
            assert sends['-tapDelegate']==('@8@0:4',0x323c3f84)
            assert sends['-startHeartbeat:inRunLoopMode:']==('v16@0:4:8@12',0x323c3fd4)
            assert sends['-stopHeartbeat:']==('v12@0:4:8',0x323c4018)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIViewTapInfo')
            assert (parent,size,fields['_delegate'],fields['_view'])==('NSObject',52,(4,'@'),(8,'@"UIView"'))
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIKeyboard')
            assert (parent,size)==('UIView',36)
            assert fields=={'m_snapshot':(28,'@"UIImage"'),'m_defaultTextTraits':(32,'@"UITextTraits"')}
            assert sends['+activeKeyboard']==('@8@0:4',0x3249d330)
            assert sends['-initWithFrame:']==('@24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x3249d190)
            assert sends['-setFrame:']==('v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8',0x3249d5a0)
            assert sends['-returnKeyEnabled']==('c8@0:4',0x3249db44)
            assert sends['-setReturnKeyEnabled:']==('v12@0:4c8',0x3249db90)
            parent,size,fields,sends=class_record(a.owner_directory/lib,'UIKeyboardImpl')
            assert (parent,size)==('UIView',196)
            assert fields['m_returnKeyEnabled']==(188,'c')
            assert sends['-returnKeyEnabled']==('c8@0:4',0x3249b49c)
            assert sends['-setReturnKeyEnabled:']==('v12@0:4c8',0x3249b4a4)
            assert sends['+sharedInstance'][0]=='@8@0:4' and sends['+releaseSharedInstance'][0]=='v8@0:4'
            for offset,sel in enumerate(('autoCapitalizationPreference','autoCorrectionPreference'),175):
                assert fields['m_'+sel]==(offset,'c') and sends['-'+sel][0]=='c8@0:4'
        owners[identity]=ext
    alert_layout(a.owner_directory/'UIKit')
    protocol_and_number(a.owner_directory)
    file_classes(a.owner_directory)
    assert len(refs)==18 and len({name for _,_,name,_ in refs})==17  # includes the previously bound pool
    print('slot\tundef\tclass\towner\textdef\ttype/sect/desc/value')
    for va,idx,name,identity in refs:
        i,entry=owners[identity][name]  # exact install name, timestamp, current and compatibility
        assert entry==(3,0,0,0), (name,entry)  # N_EXT | N_ABS, no section, zero value
        print(f'{va:04x}\t{idx}\t{name[17:]}\t{Path(identity[0]).name}\t{i}\t3/0/0/0')


if __name__=='__main__': main()
