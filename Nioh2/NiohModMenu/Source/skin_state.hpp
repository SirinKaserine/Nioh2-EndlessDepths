#pragma once
#include <memory>
struct Box{float x=0,y=0,w=0,h=0;
 bool hit(float px,float py)const{return px>=x&&px<x+w&&py>=y&&py<y+h;}
};
enum class Ink{Frame,Row,Selected,Hover,Rule,Accent,Switch,Button,Tooltip,Bar};
struct Mark{Ink kind;Box box;bool on=false;ULONGLONG pulse=0;};
using Marks=std::vector<Mark>;
inline std::shared_ptr<const Marks> page_marks;
inline void publish_marks(Marks marks){std::atomic_store(&page_marks,std::make_shared<const Marks>(std::move(marks)));}

