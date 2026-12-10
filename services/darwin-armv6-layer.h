/* Guest ABI between UIKit and the detached LayerKit model. No surface handles. */
struct rect { float x,y,width,height; };
extern const struct cls lk_layer;
extern id lk_new_view_layer(id delegate);
extern void lk_drop_view_layer(id);
extern struct rect lk_frame(id,const char *);
extern void lk_set_frame(id,const char *,struct rect);
extern struct rect lk_bounds(id,const char *);
