'use strict';

// Native parser columns are UTF-8 bytes, VS Code uses UTF-16 code units.
// Accept only exact boundaries and in-range offsets. Never cut a surrogate.
function byteIndex(text,offset){
 if(!Number.isSafeInteger(offset)||offset<0)return null;
 let bytes=0,units=0;
 for(const ch of text){
  if(bytes===offset)return units;
  bytes+=Buffer.byteLength(ch,'utf8');units+=ch.length;
  if(bytes>offset)return null;
 }
 return bytes===offset?units:null;
}
function uniqueToken(line,token){
 if(!token||token==='<EOF>'||/[\r\n]/.test(token))return null;
 const matches=[];
 const isWord=c=>c!==undefined&&/[A-Za-z0-9_]/.test(c);
 const word=/^[A-Za-z_][A-Za-z0-9_]*$/.test(token);
 for(let i=line.indexOf(token);i>=0;i=line.indexOf(token,i+Math.max(1,token.length))){
  if(word&&(isWord(line[i-1])||isWord(line[i+token.length])))continue;
  matches.push(i);
  if(matches.length>1)return null;
 }
 return matches.length===1?[matches[0],matches[0]+token.length]:null;
}
function suggestion(message){
 if(/quoted member syntax removed/i.test(message))return 'Use module.pkgExtension.method("name", (arguments,)) in alpha2.';
 if(/use a direct function call or pkgExtension\.method/i.test(message))return 'Use name(arguments) for ordinary functions, or pkgExtension.method("name", (arguments,)) for package extensions.';
 if(/reserved identifier/i.test(message))return 'Choose a name that is not a Lumino keyword.';
 if(/^unknown type list\b/i.test(message))return 'Use lst as a list type, or list name:(elementType) for a typed-list declaration.';
 if(/^unknown type long\b/i.test(message))return 'Use int; Lumino integers support arbitrary precision.';
 if(/range\(\) removed|removed instruction (?:repeat|do)\b/i.test(message))return 'Use for(var i:(int)=0,i<limit,i++):{...} or while(condition):{...}.';
 if(/loop control outside matching loop/i.test(message))return 'Place break/continue inside a matching for or while loop.';
 if(/unterminated (?:comment|string|quoted member|interpolation)/i.test(message))return 'Close the opening delimiter; a comment uses ^...^ and a string interpolation uses \\f{...}.';
 if(/expected closing (?:\/\/|\]#|#)/i.test(message))return 'Close the grouped module or quoted-member delimiter.';
 if(/expected \/\/module\/\/|expected comma in module list|invalid module list character/i.test(message))return 'Use addm //Module, OtherModule// with commas between module names.';
 if(/expected ;, got return/i.test(message))return 'Separate parameters from the return type: function name(x:(int); return:(int)):{...}.';
 if(/invalid return type|expected return, got/i.test(message))return 'Declare an explicit result type with ; return:(type). Use VOID for no result.';
 if(/try requires except or finally/i.test(message))return 'Add except ():{...} or finally:{...} after the try block.';
 if(/dictionary parameter type must be dct or any|dict declarations do not take a type/i.test(message))return 'Use dict name for inferred entries, or dct/any for a dictionary parameter.';
 if(/unexpected end of input|got <EOF>/i.test(message))return 'Check whether a statement, bracket, quote or block is still open.';
 if(/^expected .+, got .+/i.test(message))return 'Check the preceding token and the expected delimiter or keyword.';
 return '';
}
function parse(stderr,source){
 const lines=source.split(/\r\n|\n|\r/);
 // The native checker stops at its first error. Preserve multiline messages,
 // including multiline tokens, instead of treating incidental text as errors.
 const raw=String(stderr).trim().replace(/^LuminoError:\s*/i,'');
 const loc=raw.match(/^line\s+(\d+):\s*([\s\S]*)$/i);
 let message=loc?loc[2]:raw||'Syntax check failed';
 let line=loc?Number(loc[1])-1:-1,start=0,end=0,precision='none';
 const metadata=message.match(/\s+\[byte-column (\d+), byte-length (\d+)\]$/);
 if(metadata)message=message.slice(0,metadata.index);
 if(Number.isSafeInteger(line)&&line>=0&&line<lines.length){
  const text=lines[line];precision='line';end=text.length;
  if(metadata){
   const column=Number(metadata[1])-1,length=Number(metadata[2]);
   const startIndex=byteIndex(text,column),endIndex=byteIndex(text,column+length);
   if(startIndex!==null&&endIndex!==null&&endIndex>=startIndex){
    start=startIndex;end=endIndex;precision='token';
   }
  }else if(!metadata){
   // Older runtimes report just a line. Only narrow to a token explicitly named
   // by the parser, when that exact token occurs uniquely on that line.
   const named=message.match(/^(?:unexpected character|reserved identifier|invalid expression|unknown type) (\S+)$/)
     ||message.match(/^expected .+, got (\S+)$/);
   const range=named&&uniqueToken(text,named[1]);
   if(range){[start,end]=range;precision='inferred';}
  }
 }else line=0;
 const hint=suggestion(message);
 const fix=precision==='token'&&/^unknown type (list|long)$/.test(message)
   ?({list:'lst',long:'int'})[message.split(' ').pop()]:null;
 if(fix&&lines[line].slice(start,end)!==message.split(' ').pop())
  return {line,start,end,precision,message,hint,fix:null};
 return {line,start,end,precision,message,hint,fix};
}
function displayMessage(e){
 const where=e.precision==='none'?'\n(No source position reported.)':
  e.precision==='inferred'?'\n(Token position inferred from the reported line.)':'';
 return e.message+(e.hint?'\nSuggestion: '+e.hint:'')+where;
}
module.exports={parse,displayMessage,byteIndex};
