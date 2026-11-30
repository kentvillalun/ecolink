import Image from "next/image";

export const LogoWithName = ({ nameSize = "text-xl", logoSize = "max-w-10", className = '' }) => {
  return (
    <div className={`${className} flex flex-row w-full items-center gap-2`}>
      <div className={`${logoSize} relative w-full aspect-square`}>
        <Image
          src="/logos/logo-w-inner.svg"
          alt="EcoLink logo"
          fill
          priority
        />
      </div>
      <p className={`font-sans ${nameSize} text-wordmark text-ink font-extrabold leading-none`}>
        eco<span className="text-lime-text">link</span>
      </p>
    </div>
  );
};
